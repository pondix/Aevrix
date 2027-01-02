#pragma once
#include "core.hpp"
namespace av {
// One bounded, synchronous pool per generated Linux module. Other platforms
// already use their OS worker pools. Overlapping calls fall back to their own
// workers instead of blocking behind the pool. Destruction joins all workers.
// Retain the established fixed-count fast path for normal release builds.
// Larger caps opt into variable-sized batches and lazy worker growth.
inline S linux_fixed_worker_pool(unsigned threads){
    return S(R"POOL(
#if defined(__linux__)
#include <unistd.h>
#include <sys/types.h>
#define AV_POOL_SIZE )POOL")+num(threads)+R"POOL(u
typedef struct {
    pthread_mutex_t gate,lock;
    pthread_cond_t ready,done;
    pthread_t thread[AV_POOL_SIZE];
    size_t index[AV_POOL_SIZE];
    bool started[AV_POOL_SIZE];
    bool initialized,stop;
    unsigned remaining,available;
    uint64_t epoch;
    void *(*worker)(void *);
    unsigned char *jobs;
    size_t stride;
    pid_t pid;
} av_pool_state;
static av_pool_state av_pool = {
    .gate=PTHREAD_MUTEX_INITIALIZER,.lock=PTHREAD_MUTEX_INITIALIZER,
    .ready=PTHREAD_COND_INITIALIZER,.done=PTHREAD_COND_INITIALIZER
};
static void __attribute__((constructor)) av_pool_owner(void){av_pool.pid=getpid();}
static void *av_pool_thread(void *arg){
    size_t index=*(size_t *)arg;
    uint64_t seen=0;
    pthread_mutex_lock(&av_pool.lock);
    for(;;){
        while(!av_pool.stop && seen==av_pool.epoch)
            pthread_cond_wait(&av_pool.ready,&av_pool.lock);
        if(av_pool.stop)break;
        seen=av_pool.epoch;
        void *(*worker)(void *)=av_pool.worker;
        void *job=av_pool.jobs+index*av_pool.stride;
        pthread_mutex_unlock(&av_pool.lock);
        worker(job);
        pthread_mutex_lock(&av_pool.lock);
        if(--av_pool.remaining==0)pthread_cond_signal(&av_pool.done);
    }
    pthread_mutex_unlock(&av_pool.lock);
    return NULL;
}
// Gate is never held while another call needs it to finish. A busy pool
// returns false so a concurrent caller can use the regular synchronous path.
static bool av_pool_run(void *(*worker)(void *),void *jobs,size_t stride){
    if(getpid()!=av_pool.pid||pthread_mutex_trylock(&av_pool.gate)!=0)return false;
    pthread_mutex_lock(&av_pool.lock);
    if(!av_pool.initialized){
        av_pool.initialized=true;
        for(size_t j=1;j<AV_POOL_SIZE;j++){
            av_pool.index[j]=j;
            if(pthread_create(&av_pool.thread[j],NULL,av_pool_thread,&av_pool.index[j])==0){
                av_pool.started[j]=true;
                av_pool.available++;
            }
        }
    }
    av_pool.worker=worker;av_pool.jobs=jobs;av_pool.stride=stride;
    av_pool.remaining=av_pool.available;
    av_pool.epoch++;
    pthread_cond_broadcast(&av_pool.ready);
    pthread_mutex_unlock(&av_pool.lock);
    for(size_t j=0;j<AV_POOL_SIZE;j++)if(!av_pool.started[j])
        worker((unsigned char *)jobs+j*stride);
    pthread_mutex_lock(&av_pool.lock);
    while(av_pool.remaining)pthread_cond_wait(&av_pool.done,&av_pool.lock);
    // Do not retain the caller's stack address after completing the batch.
    av_pool.jobs=NULL;av_pool.worker=NULL;
    pthread_mutex_unlock(&av_pool.lock);
    pthread_mutex_unlock(&av_pool.gate);
    return true;
}
static void __attribute__((destructor)) av_pool_shutdown(void){
    if(getpid()!=av_pool.pid)return; // child cannot join its parent's threads
    pthread_mutex_lock(&av_pool.gate);
    pthread_mutex_lock(&av_pool.lock);
    av_pool.stop=true;
    pthread_cond_broadcast(&av_pool.ready);
    pthread_mutex_unlock(&av_pool.lock);
    for(size_t j=1;j<AV_POOL_SIZE;j++)if(av_pool.started[j]&&pthread_join(av_pool.thread[j],NULL)!=0)abort();
    pthread_mutex_unlock(&av_pool.gate);
}
#endif
)POOL";
}
inline S linux_worker_pool(unsigned threads){
    if(threads<=4)return linux_fixed_worker_pool(threads);
    return S(R"POOL(
#if defined(__linux__)
#include <unistd.h>
#include <sys/types.h>
#define AV_POOL_SIZE )POOL")+num(threads)+R"POOL(u
typedef struct {
    pthread_mutex_t gate,lock;
    pthread_cond_t ready,done;
    pthread_t thread[AV_POOL_SIZE];
    size_t index[AV_POOL_SIZE];
    bool started[AV_POOL_SIZE];
    bool stop;
    unsigned remaining;
    size_t active;
    uint64_t epoch;
    void *(*worker)(void *);
    unsigned char *jobs;
    size_t stride;
    pid_t pid;
} av_pool_state;
static av_pool_state av_pool = {
    .gate=PTHREAD_MUTEX_INITIALIZER,.lock=PTHREAD_MUTEX_INITIALIZER,
    .ready=PTHREAD_COND_INITIALIZER,.done=PTHREAD_COND_INITIALIZER
};
static void __attribute__((constructor)) av_pool_owner(void){av_pool.pid=getpid();}
static void *av_pool_thread(void *arg){
    size_t index=*(size_t *)arg;
    uint64_t seen=0;
    pthread_mutex_lock(&av_pool.lock);
    for(;;){
        while(!av_pool.stop && seen==av_pool.epoch)
            pthread_cond_wait(&av_pool.ready,&av_pool.lock);
        if(av_pool.stop)break;
        seen=av_pool.epoch;
        if(index>=av_pool.active)continue;
        void *(*worker)(void *)=av_pool.worker;
        void *job=av_pool.jobs+index*av_pool.stride;
        pthread_mutex_unlock(&av_pool.lock);
        worker(job);
        pthread_mutex_lock(&av_pool.lock);
        if(--av_pool.remaining==0)pthread_cond_signal(&av_pool.done);
    }
    pthread_mutex_unlock(&av_pool.lock);
    return NULL;
}
// Gate is never held while another call needs it to finish. A busy pool
// returns false so a concurrent caller can use the regular synchronous path.
static bool av_pool_run(void *(*worker)(void *),void *jobs,size_t stride,size_t active){
    if(active<2||active>AV_POOL_SIZE||getpid()!=av_pool.pid||pthread_mutex_trylock(&av_pool.gate)!=0)return false;
    pthread_mutex_lock(&av_pool.lock);
    // Grow on demand; idle workers outside this batch never touch its jobs.
    av_pool.remaining=0;
    for(size_t j=1;j<active;j++){
        if(!av_pool.started[j]){
            av_pool.index[j]=j;
            if(pthread_create(&av_pool.thread[j],NULL,av_pool_thread,&av_pool.index[j])==0)
                av_pool.started[j]=true;
        }
        if(av_pool.started[j])av_pool.remaining++;
    }
    av_pool.worker=worker;av_pool.jobs=jobs;av_pool.stride=stride;av_pool.active=active;
    av_pool.epoch++;
    pthread_cond_broadcast(&av_pool.ready);
    pthread_mutex_unlock(&av_pool.lock);
    for(size_t j=0;j<active;j++)if(!av_pool.started[j])
        worker((unsigned char *)jobs+j*stride);
    pthread_mutex_lock(&av_pool.lock);
    while(av_pool.remaining)pthread_cond_wait(&av_pool.done,&av_pool.lock);
    // Do not retain the caller's stack address after completing the batch.
    av_pool.jobs=NULL;av_pool.worker=NULL;av_pool.active=0;
    pthread_mutex_unlock(&av_pool.lock);
    pthread_mutex_unlock(&av_pool.gate);
    return true;
}
static void __attribute__((destructor)) av_pool_shutdown(void){
    if(getpid()!=av_pool.pid)return; // child cannot join its parent's threads
    pthread_mutex_lock(&av_pool.gate);
    pthread_mutex_lock(&av_pool.lock);
    av_pool.stop=true;
    pthread_cond_broadcast(&av_pool.ready);
    pthread_mutex_unlock(&av_pool.lock);
    for(size_t j=1;j<AV_POOL_SIZE;j++)if(av_pool.started[j]&&pthread_join(av_pool.thread[j],NULL)!=0)abort();
    pthread_mutex_unlock(&av_pool.gate);
}
#endif
)POOL";
}
}
