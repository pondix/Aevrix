/* Native bounded compute tasks. Workers may only execute compiler-validated
 * scalar task code. They never access the managed allocator, I/O or DBs. */
#include "av_runtime.h"
#include <setjmp.h>
#include <stdlib.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <process.h>
#else
#include <pthread.h>
#endif
struct av_task_handle {
#ifdef _WIN32
    HANDLE thread;
#else
    pthread_t thread;
#endif
    bool started,joined,ok;
    av_task_entry entry;
    av_task_value args[8],result;
    const char *error;
};
static unsigned active_tasks;
#ifdef _WIN32
static unsigned __stdcall task_worker(void *p)
#else
static void *task_worker(void *p)
#endif
{
    av_task t=p;jmp_buf handler;
    // av_fail in the worker records a literal diagnostic and unwinds only this thread.
    av_task_error_scope(&handler,&t->error);
    if(setjmp(handler)==0){t->result=t->entry(t->args);t->ok=true;}
    av_task_error_scope(NULL,NULL);
#ifdef _WIN32
    return 0;
#else
    return NULL;
#endif
}
static void task_join(av_task t){
    if(!t->started||t->joined)return;
#ifdef _WIN32
    if(WaitForSingleObject(t->thread,INFINITE)!=WAIT_OBJECT_0)av_fail("task join failed");
    CloseHandle(t->thread);
#else
    if(pthread_join(t->thread,NULL))av_fail("task join failed");
#endif
    t->joined=true;--active_tasks;
}
static void task_cleanup(void *p){task_join((av_task)p);}
av_task av_spawn(av_task_entry entry,const av_task_value *args,size_t count){
    if(count>8)av_fail("task argument limit exceeded");
    if(active_tasks>=32)av_fail("at most 32 unjoined compute tasks");
    av_task t=av_alloc(sizeof *t);t->entry=entry;if(count)memcpy(t->args,args,count*sizeof *args);
    av_set_finalizer(t,task_cleanup);
#ifdef _WIN32
    t->thread=(HANDLE)_beginthreadex(NULL,0,task_worker,t,0,NULL);if(!t->thread)av_fail("task creation failed");
#else
    if(pthread_create(&t->thread,NULL,task_worker,t))av_fail("task creation failed");
#endif
    t->started=true;++active_tasks;return t;
}
#define TASK_RESULT(NAME,TYPE,FIELD) \
TYPE av_await_##NAME(av_task t){task_join(t);if(!t->ok)av_fail(t->error?t->error:"compute task failed");return t->result.FIELD;} \
av_task_result_##NAME av_try_await_##NAME(av_task t){task_join(t);return (av_task_result_##NAME){t->ok,t->ok?t->result.FIELD:(TYPE)0};}
TASK_RESULT(u64,uint64_t,u64)
TASK_RESULT(i64,int64_t,i64)
TASK_RESULT(f64,double,f64)
TASK_RESULT(bool,bool,boolean)
