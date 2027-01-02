#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
/* Same semantics, compiler, flags and input arrays as Aevrix generated code. */
int c_fused(const uint64_t *a,size_t na,const uint64_t *b,size_t nb,const uint64_t *r,size_t nr,uint64_t wanted,uint64_t *out) {
    if(!out) return 1;
    if(na&&!a) return 1;
    if(nb!=na) return 2;
    if(nb&&!b) return 1;
    if(nr!=na) return 2;
    if(nr&&!r) return 1;
    uint64_t x=0;
    for(size_t i=0;i<na;i++) x += r[i]==wanted ? a[i]*b[i] : 0;
    *out=x; return 0;
}
/* A natural but materializing data-pipeline implementation.
 * Scratch is supplied before timing to avoid charging allocation to C. */
int c_materialized(const uint64_t *a,size_t na,const uint64_t *b,size_t nb,const uint64_t *r,size_t nr,uint64_t wanted,uint64_t *out,uint64_t *scratch) {
    if(!out) return 1;
    if(na&&!a) return 1;
    if(nb!=na) return 2;
    if(nb&&!b) return 1;
    if(nr!=na) return 2;
    if(nr&&!r) return 1;
    for(size_t i=0;i<na;i++) scratch[i]=a[i]*b[i];
    uint64_t x=0;
    for(size_t i=0;i<na;i++) x += r[i]==wanted ? scratch[i] : 0;
    *out=x; return 0;
}
int c_moments_fused(const uint64_t *a,size_t n,uint64_t *out) {
    if(!out||(n&&!a))return 1;
    uint64_t s=0,q=0;
    for(size_t i=0;i<n;i++){ s+=a[i];q+=a[i]*a[i]; }
    *out=s+q; return 0;
}
int c_moments_separate(const uint64_t *a,size_t n,uint64_t *out) {
    if(!out||(n&&!a))return 1;
    uint64_t s=0,q=0;
    for(size_t i=0;i<n;i++)s+=a[i];
    for(size_t i=0;i<n;i++)q+=a[i]*a[i];
    *out=s+q; return 0;
}
void init_data(uint64_t *a,uint64_t *b,uint64_t *r,size_t n) {
    uint64_t x=1234567;
    for(size_t i=0;i<n;i++){
        x=x*6364136223846793005ULL+1; a[i]=(x>>32)%100000;
        x=x*6364136223846793005ULL+1; b[i]=(x>>32)%100;
        x=x*6364136223846793005ULL+1; r[i]=(x>>32)%8;
    }
}
#include <stdbool.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
typedef HANDLE bench_thread;
#else
#include <pthread.h>
typedef pthread_t bench_thread;
#endif
#ifndef BENCH_MIN_ROWS
#define BENCH_MIN_ROWS 1048576u
#endif
#ifndef BENCH_WORKERS
#define BENCH_WORKERS 4
#endif
#if BENCH_WORKERS < 2 || BENCH_WORKERS > 32
#error BENCH_WORKERS must be 2..32
#endif
#include "reused_workers.h"
typedef struct {const uint64_t *a,*b,*r;size_t n;uint64_t wanted,result;} rev_job;
static void *rev_worker(void *arg) {
    rev_job *j=arg; uint64_t s=0;
    for(size_t i=0;i<j->n;i++) s+=j->r[i]==j->wanted?j->a[i]*j->b[i]:0;
    j->result=s; return NULL;
}
#ifdef _WIN32
static DWORD WINAPI rev_win(LPVOID v){rev_worker(v);return 0;}
#endif
int c_parallel4(const uint64_t *a,size_t na,const uint64_t *b,size_t nb,const uint64_t *r,size_t nr,uint64_t wanted,uint64_t *out){
    if((na<BENCH_MIN_ROWS||na<BENCH_WORKERS)) return c_fused(a,na,b,nb,r,nr,wanted,out);
    if(!out) return 1;
    if(na&&!a) return 1;
    if(nb!=na) return 2;
    if(nb&&!b) return 1;
    if(nr!=na) return 2;
    if(nr&&!r) return 1;
    bench_thread tids[BENCH_WORKERS];bool started[BENCH_WORKERS]={false};rev_job jobs[BENCH_WORKERS];
    size_t base=na/BENCH_WORKERS,rem=na%BENCH_WORKERS,offset=0;
    for(size_t j=0;j<BENCH_WORKERS;j++){size_t len=base+(j<rem);jobs[j]=(rev_job){a+offset,b+offset,r+offset,len,wanted,0};offset+=len;}
#ifdef AEVRIX_BENCH_REUSE
    if(bench_pool_run(rev_worker,jobs,sizeof(rev_job))){uint64_t total=0;for(size_t j=0;j<BENCH_WORKERS;j++)total+=jobs[j].result;*out=total;return 0;}
#endif
    for(size_t j=1;j<BENCH_WORKERS;j++){
#ifdef _WIN32
        tids[j]=CreateThread(NULL,0,rev_win,&jobs[j],0,NULL);if(tids[j])started[j]=true;else rev_worker(&jobs[j]);
#else
        if(pthread_create(&tids[j],NULL,rev_worker,&jobs[j])==0)started[j]=true;else rev_worker(&jobs[j]);
#endif
    }
    rev_worker(&jobs[0]);uint64_t total=0;
    for(size_t j=0;j<BENCH_WORKERS;j++){
#ifdef _WIN32
        if(started[j]){if(WaitForSingleObject(tids[j],INFINITE)!=WAIT_OBJECT_0)abort();CloseHandle(tids[j]);}
#else
        if(started[j]&&pthread_join(tids[j],NULL)!=0)abort();
#endif
        total+=jobs[j].result;
    }
    *out=total;return 0;
}
typedef struct {const uint64_t *a;size_t n;uint64_t s,q;} mom_job;
static void *mom_worker(void *arg) {
    mom_job *j=arg; uint64_t s=0,q=0;
    for(size_t i=0;i<j->n;i++) {s+=j->a[i];q+=j->a[i]*j->a[i];}
    j->s=s;j->q=q;return NULL;
}
#ifdef _WIN32
static DWORD WINAPI mom_win(LPVOID v){mom_worker(v);return 0;}
#endif
int c_moments_parallel4(const uint64_t *a,size_t n,uint64_t *out) {
    if((n<BENCH_MIN_ROWS||n<BENCH_WORKERS))return c_moments_fused(a,n,out);
    if(!out||(n&&!a))return 1;
    bench_thread tids[BENCH_WORKERS];bool started[BENCH_WORKERS]={false};mom_job jobs[BENCH_WORKERS];
    size_t base=n/BENCH_WORKERS,rem=n%BENCH_WORKERS,offset=0;
    for(size_t j=0;j<BENCH_WORKERS;j++){size_t len=base+(j<rem);jobs[j]=(mom_job){a+offset,len,0,0};offset+=len;}
#ifdef AEVRIX_BENCH_REUSE
    if(bench_pool_run(mom_worker,jobs,sizeof(mom_job))){uint64_t s=0,q=0;for(size_t j=0;j<BENCH_WORKERS;j++){s+=jobs[j].s;q+=jobs[j].q;}*out=s+q;return 0;}
#endif
    for(size_t j=1;j<BENCH_WORKERS;j++){
#ifdef _WIN32
        tids[j]=CreateThread(NULL,0,mom_win,&jobs[j],0,NULL);if(tids[j])started[j]=true;else mom_worker(&jobs[j]);
#else
        if(pthread_create(&tids[j],NULL,mom_worker,&jobs[j])==0)started[j]=true;else mom_worker(&jobs[j]);
#endif
    }
    mom_worker(&jobs[0]);uint64_t s=0,q=0;
    for(size_t j=0;j<BENCH_WORKERS;j++){
#ifdef _WIN32
        if(started[j]){if(WaitForSingleObject(tids[j],INFINITE)!=WAIT_OBJECT_0)abort();CloseHandle(tids[j]);}
#else
        if(started[j]&&pthread_join(tids[j],NULL)!=0)abort();
#endif
        s+=jobs[j].s;q+=jobs[j].q;
    }
    *out=s+q;return 0;
}
static inline uint64_t mix_one(uint64_t a) {
    uint64_t b=(a^(a>>33))*UINT64_C(18397679294719823053);
    uint64_t d=(b^(b>>33))*UINT64_C(14181476777654086739);
    return d^(d>>33);
}
int c_mix(const uint64_t *a,size_t n,uint64_t *out) {
    if(!out||(n&&!a))return 1;
    uint64_t s=0;for(size_t i=0;i<n;i++)s+=mix_one(a[i]);*out=s;return 0;
}
typedef struct {const uint64_t *a;size_t n;uint64_t s;} mix_job;
static void *mix_worker(void *p){mix_job *j=p;uint64_t s=0;for(size_t i=0;i<j->n;i++)s+=mix_one(j->a[i]);j->s=s;return NULL;}
#ifdef _WIN32
static DWORD WINAPI mix_win(LPVOID v){mix_worker(v);return 0;}
#endif
int c_mix_parallel4(const uint64_t *a,size_t n,uint64_t *out){
    if((n<BENCH_MIN_ROWS||n<BENCH_WORKERS))return c_mix(a,n,out);
    if(!out||(n&&!a))return 1;
    bench_thread tids[BENCH_WORKERS];bool started[BENCH_WORKERS]={false};mix_job jobs[BENCH_WORKERS];
    size_t base=n/BENCH_WORKERS,rem=n%BENCH_WORKERS,offset=0;
    for(size_t j=0;j<BENCH_WORKERS;j++){size_t len=base+(j<rem);jobs[j]=(mix_job){a+offset,len,0};offset+=len;}
#ifdef AEVRIX_BENCH_REUSE
    if(bench_pool_run(mix_worker,jobs,sizeof(mix_job))){uint64_t total=0;for(size_t j=0;j<BENCH_WORKERS;j++)total+=jobs[j].s;*out=total;return 0;}
#endif
    for(size_t j=1;j<BENCH_WORKERS;j++){
#ifdef _WIN32
        tids[j]=CreateThread(NULL,0,mix_win,&jobs[j],0,NULL);if(tids[j])started[j]=true;else mix_worker(&jobs[j]);
#else
        if(pthread_create(&tids[j],NULL,mix_worker,&jobs[j])==0)started[j]=true;else mix_worker(&jobs[j]);
#endif
    }
    mix_worker(&jobs[0]);uint64_t total=0;
    for(size_t j=0;j<BENCH_WORKERS;j++){
#ifdef _WIN32
        if(started[j]){if(WaitForSingleObject(tids[j],INFINITE)!=WAIT_OBJECT_0)abort();CloseHandle(tids[j]);}
#else
        if(started[j]&&pthread_join(tids[j],NULL)!=0)abort();
#endif
        total+=jobs[j].s;
    }
    *out=total;return 0;
}
int c_dot(const double *a,size_t na,const double *b,size_t nb,double *out) {
    if(!out||(na&&!a))return 1;
    if(na!=nb)return 2;
    if(nb&&!b)return 1;
    double sum=0;for(size_t i=0;i<na;i++)sum+=a[i]*b[i];*out=sum;return 0;
}
typedef struct {const double *a,*b;size_t n;double sum;} dot_job;
static void *dot_worker(void *p){dot_job *j=p;double s=0;for(size_t i=0;i<j->n;i++)s+=j->a[i]*j->b[i];j->sum=s;return NULL;}
#ifdef _WIN32
static DWORD WINAPI dot_win(LPVOID v){dot_worker(v);return 0;}
#endif
int c_dot_parallel4(const double *a,size_t na,const double *b,size_t nb,double *out) {
    if((na<BENCH_MIN_ROWS||na<BENCH_WORKERS))return c_dot(a,na,b,nb,out);
    if(!out||(na&&!a))return 1;if(na!=nb)return 2;if(nb&&!b)return 1;
    bench_thread tids[BENCH_WORKERS];bool started[BENCH_WORKERS]={false};dot_job jobs[BENCH_WORKERS];
    size_t base=na/BENCH_WORKERS,rem=na%BENCH_WORKERS,offset=0;
    for(size_t j=0;j<BENCH_WORKERS;j++){size_t len=base+(j<rem);jobs[j]=(dot_job){a+offset,b+offset,len,0};offset+=len;}
#ifdef AEVRIX_BENCH_REUSE
    if(bench_pool_run(dot_worker,jobs,sizeof(dot_job))){double total=0;for(size_t j=0;j<BENCH_WORKERS;j++)total+=jobs[j].sum;*out=total;return 0;}
#endif
    for(size_t j=1;j<BENCH_WORKERS;j++){
#ifdef _WIN32
        tids[j]=CreateThread(NULL,0,dot_win,&jobs[j],0,NULL);if(tids[j])started[j]=true;else dot_worker(&jobs[j]);
#else
        if(pthread_create(&tids[j],NULL,dot_worker,&jobs[j])==0)started[j]=true;else dot_worker(&jobs[j]);
#endif
    }
    dot_worker(&jobs[0]);double s=0;
    for(size_t j=0;j<BENCH_WORKERS;j++){
#ifdef _WIN32
        if(started[j]){if(WaitForSingleObject(tids[j],INFINITE)!=WAIT_OBJECT_0)abort();CloseHandle(tids[j]);}
#else
        if(started[j]&&pthread_join(tids[j],NULL)!=0)abort();
#endif
        s+=jobs[j].sum;
    }
    *out=s;return 0;
}
void init_f64(double *a,double *b,size_t n){
    uint64_t x=4567;
    for(size_t i=0;i<n;i++){x=x*UINT64_C(6364136223846793005)+1;a[i]=(double)((x>>32)%100000)*0.00001;x=x*UINT64_C(6364136223846793005)+1;b[i]=(double)((x>>32)%100000)*0.00001;}
}
/* Identical fused map, with caller-guaranteed disjoint output. */
int c_map(const uint64_t *a,size_t na,const uint64_t *b,size_t nb,uint64_t *restrict out,size_t nout) {
    if((na&&!a)||(nb&&!b)||(nout&&!out))return 1;
    if(na!=nb||na!=nout)return 2;
    for(size_t i=0;i<na;i++)out[i]=(a[i]^b[i])*UINT64_C(3);
    return 0;
}
int c_map_twopass(const uint64_t *a,size_t na,const uint64_t *b,size_t nb,uint64_t *restrict out,size_t nout,uint64_t *restrict temp) {
    if((na&&!a)||(nb&&!b)||(nout&&(!out||!temp)))return 1;
    if(na!=nb||na!=nout)return 2;
    for(size_t i=0;i<na;i++)temp[i]=a[i]^b[i];
    for(size_t i=0;i<na;i++)out[i]=temp[i]*UINT64_C(3);
    return 0;
}
typedef struct {const uint64_t *a,*b;uint64_t *out;size_t n;} map_job;
static void *map_worker(void *p){map_job *j=p;c_map(j->a,j->n,j->b,j->n,j->out,j->n);return NULL;}
#ifdef _WIN32
static DWORD WINAPI map_win(LPVOID v){map_worker(v);return 0;}
#endif
int c_map_parallel4(const uint64_t *a,size_t na,const uint64_t *b,size_t nb,uint64_t *out,size_t nout){
    if((na<BENCH_MIN_ROWS||na<BENCH_WORKERS))return c_map(a,na,b,nb,out,nout);
    if(!a||!b||!out)return 1;if(na!=nb||na!=nout)return 2;
    bench_thread tids[BENCH_WORKERS];bool started[BENCH_WORKERS]={false};map_job jobs[BENCH_WORKERS];
    size_t base=na/BENCH_WORKERS,rem=na%BENCH_WORKERS,offset=0;
    for(size_t j=0;j<BENCH_WORKERS;j++){size_t len=base+(j<rem);jobs[j]=(map_job){a+offset,b+offset,out+offset,len};offset+=len;}
#ifdef AEVRIX_BENCH_REUSE
    if(bench_pool_run(map_worker,jobs,sizeof(map_job))){return 0;}
#endif
    for(size_t j=1;j<BENCH_WORKERS;j++){
#ifdef _WIN32
        tids[j]=CreateThread(NULL,0,map_win,&jobs[j],0,NULL);if(tids[j])started[j]=true;else map_worker(&jobs[j]);
#else
        if(pthread_create(&tids[j],NULL,map_worker,&jobs[j])==0)started[j]=true;else map_worker(&jobs[j]);
#endif
    }
    map_worker(&jobs[0]);
    for(size_t j=1;j<BENCH_WORKERS;j++){
#ifdef _WIN32
        if(started[j]){if(WaitForSingleObject(tids[j],INFINITE)!=WAIT_OBJECT_0)abort();CloseHandle(tids[j]);}
#else
        if(started[j]&&pthread_join(tids[j],NULL)!=0)abort();
#endif
    }
    return 0;
}
