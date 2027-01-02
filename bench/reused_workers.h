/* Benchmark-only matching worker reuse policy. Apache-2.0. */
#if defined(AEVRIX_BENCH_REUSE)

#if defined(__linux__)
#include <unistd.h>
#include <sys/types.h>
#define BENCH_POOL_SIZE BENCH_WORKERS
typedef struct {
    pthread_mutex_t gate,lock;
    pthread_cond_t ready,done;
    pthread_t thread[BENCH_POOL_SIZE];
    size_t index[BENCH_POOL_SIZE];
    bool started[BENCH_POOL_SIZE];
    bool initialized,stop;
    unsigned remaining,available;
    uint64_t epoch;
    void *(*worker)(void *);
    unsigned char *jobs;
    size_t stride;
    pid_t pid;
} bench_pool_state;
static bench_pool_state bench_pool = {
    .gate=PTHREAD_MUTEX_INITIALIZER,.lock=PTHREAD_MUTEX_INITIALIZER,
    .ready=PTHREAD_COND_INITIALIZER,.done=PTHREAD_COND_INITIALIZER
};
static void __attribute__((constructor)) bench_pool_owner(void){bench_pool.pid=getpid();}
static void *bench_pool_thread(void *arg){
    size_t index=*(size_t *)arg;
    uint64_t seen=0;
    pthread_mutex_lock(&bench_pool.lock);
    for(;;){
        while(!bench_pool.stop && seen==bench_pool.epoch)
            pthread_cond_wait(&bench_pool.ready,&bench_pool.lock);
        if(bench_pool.stop)break;
        seen=bench_pool.epoch;
        void *(*worker)(void *)=bench_pool.worker;
        void *job=bench_pool.jobs+index*bench_pool.stride;
        pthread_mutex_unlock(&bench_pool.lock);
        worker(job);
        pthread_mutex_lock(&bench_pool.lock);
        if(--bench_pool.remaining==0)pthread_cond_signal(&bench_pool.done);
    }
    pthread_mutex_unlock(&bench_pool.lock);
    return NULL;
}
// Gate is never held while another call needs it to finish. A busy pool
// returns false so a concurrent caller can use the regular synchronous path.
static bool bench_pool_run(void *(*worker)(void *),void *jobs,size_t stride){
    if(getpid()!=bench_pool.pid||pthread_mutex_trylock(&bench_pool.gate)!=0)return false;
    pthread_mutex_lock(&bench_pool.lock);
    if(!bench_pool.initialized){
        bench_pool.initialized=true;
        for(size_t j=1;j<BENCH_POOL_SIZE;j++){
            bench_pool.index[j]=j;
            if(pthread_create(&bench_pool.thread[j],NULL,bench_pool_thread,&bench_pool.index[j])==0){
                bench_pool.started[j]=true;
                bench_pool.available++;
            }
        }
    }
    bench_pool.worker=worker;bench_pool.jobs=jobs;bench_pool.stride=stride;
    bench_pool.remaining=bench_pool.available;
    bench_pool.epoch++;
    pthread_cond_broadcast(&bench_pool.ready);
    pthread_mutex_unlock(&bench_pool.lock);
    for(size_t j=0;j<BENCH_POOL_SIZE;j++)if(!bench_pool.started[j])
        worker((unsigned char *)jobs+j*stride);
    pthread_mutex_lock(&bench_pool.lock);
    while(bench_pool.remaining)pthread_cond_wait(&bench_pool.done,&bench_pool.lock);
    // Do not retain the caller's stack address after completing the batch.
    bench_pool.jobs=NULL;bench_pool.worker=NULL;
    pthread_mutex_unlock(&bench_pool.lock);
    pthread_mutex_unlock(&bench_pool.gate);
    return true;
}
static void __attribute__((destructor)) bench_pool_shutdown(void){
    if(getpid()!=bench_pool.pid)return; // child cannot join its parent's threads
    pthread_mutex_lock(&bench_pool.gate);
    pthread_mutex_lock(&bench_pool.lock);
    bench_pool.stop=true;
    pthread_cond_broadcast(&bench_pool.ready);
    pthread_mutex_unlock(&bench_pool.lock);
    for(size_t j=1;j<BENCH_POOL_SIZE;j++)if(bench_pool.started[j]&&pthread_join(bench_pool.thread[j],NULL)!=0)abort();
    pthread_mutex_unlock(&bench_pool.gate);
}
#endif

#if defined(__APPLE__)
#include <dispatch/dispatch.h>
typedef struct { void *(*fn)(void *); unsigned char *jobs; size_t stride; } bench_dispatch;
static void bench_dispatch_worker(void *raw,size_t index){
    bench_dispatch *x=raw;x->fn(x->jobs+index*x->stride);
}
static bool bench_pool_run(void *(*fn)(void *),void *jobs,size_t stride){
    bench_dispatch context={fn,jobs,stride};
    dispatch_apply_f(BENCH_WORKERS,dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT,0),&context,bench_dispatch_worker);
    return true;
}
#elif defined(_WIN32)
typedef struct {void *(*fn)(void *);void *job;} bench_winjob;
static VOID CALLBACK bench_reuse_win(PTP_CALLBACK_INSTANCE instance, PVOID raw, PTP_WORK work){
    (void)instance;(void)work;bench_winjob *p=raw;p->fn(p->job);
}
static bool bench_pool_run(void *(*fn)(void *),void *jobs,size_t stride){
    bench_winjob batch[BENCH_WORKERS];PTP_WORK work[BENCH_WORKERS]={NULL};
    for(size_t j=0;j<BENCH_WORKERS;j++)batch[j]=(bench_winjob){fn,(unsigned char*)jobs+j*stride};
    for(size_t j=1;j<BENCH_WORKERS;j++){work[j]=CreateThreadpoolWork(bench_reuse_win,&batch[j],NULL);
        if(work[j])SubmitThreadpoolWork(work[j]);else fn(batch[j].job);}
    fn(batch[0].job);
    for(size_t j=1;j<BENCH_WORKERS;j++)if(work[j]){WaitForThreadpoolWorkCallbacks(work[j],FALSE);CloseThreadpoolWork(work[j]);}
    return true;
}
#elif !defined(__linux__)
static bool bench_pool_run(void *(*fn)(void *),void *jobs,size_t stride){(void)fn;(void)jobs;(void)stride;return false;}
#endif
#endif
