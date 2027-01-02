#pragma once
namespace av {
inline constexpr const char* av_runtime_h = R"AEVRIX_SRC(#ifndef AV_RUNTIME_H
#define AV_RUNTIME_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <setjmp.h>
typedef struct av_block av_block;
typedef struct av_sqlite_session *av_sqlite;
typedef struct av_sqlite_statement *av_stmt;
typedef struct { const char *data; av_block *owner; } av_str;
typedef struct { uint64_t *data; size_t len; } av_u64s;
typedef struct { double *data; size_t len; } av_f64s;
typedef struct av_dictionary *av_dict;
typedef struct { bool ok; uint64_t value; } av_parse_u64_result;
typedef struct { bool ok; int64_t value; } av_parse_i64_result;
av_parse_u64_result av_try_parse_u64(const char *s);
av_parse_i64_result av_try_parse_i64(const char *s);
bool av_is_cleaning(void);
void av_init(int argc, char **argv);
_Noreturn void av_fail(const char *msg);
/* For native embedders: install matching max_align_t-aligned raw allocation
   callbacks before av_init or any managed allocations. Both or neither. */
typedef void *(*av_allocate_fn)(size_t bytes,void *context);
typedef void (*av_deallocate_fn)(void *memory,void *context);
bool av_configure_allocator(av_allocate_fn allocate,av_deallocate_fn deallocate,void *context);
void *av_alloc(size_t size);
/* Internal runtime helper: overwrite all length bytes before publication. */
char *av_text_overwrite(size_t length);
av_block *av_owner(const void *p);
void av_hold(av_block *p);
void av_drop(av_block *p);
typedef void (*av_finalizer)(void *);
void av_set_finalizer(void *p,av_finalizer fn);
av_block *av_scope_mark(void);
void av_scope_cleanup(av_block *mark,const void *keep);
void av_enter(void);
void av_leave(void);
/* Native generated code can inline depth accounting without changing its limit. */
#ifdef AV_ENABLE_TASKS
extern _Thread_local uint64_t av_depth;
#else
extern uint64_t av_depth;
#endif
extern uint64_t av_depth_limit;
static inline void av_fast_enter(void) {
    if(av_depth>=av_depth_limit) av_fail("call depth limit exceeded");
    ++av_depth;
}
static inline void av_fast_leave(void) {
    if(!av_depth) av_fail("invalid call depth");
    --av_depth;
}
// Only scalar compute tasks can enter this worker-local error scope.
void av_task_error_scope(jmp_buf *handler,const char **message);
typedef union { uint64_t u64; int64_t i64; double f64; bool boolean; } av_task_value;
typedef av_task_value (*av_task_entry)(const av_task_value *);
typedef struct av_task_handle *av_task;
av_task av_spawn(av_task_entry entry,const av_task_value *args,size_t count);
typedef struct { bool ok; uint64_t value; } av_task_result_u64;
static inline av_task av_retain_task_u64(av_task t) { av_hold(av_owner(t));return t; }
static inline void av_release_task_u64(av_task t) { av_drop(av_owner(t)); }
uint64_t av_await_u64(av_task t);
av_task_result_u64 av_try_await_u64(av_task t);
typedef struct { bool ok; int64_t value; } av_task_result_i64;
static inline av_task av_retain_task_i64(av_task t) { av_hold(av_owner(t));return t; }
static inline void av_release_task_i64(av_task t) { av_drop(av_owner(t)); }
int64_t av_await_i64(av_task t);
av_task_result_i64 av_try_await_i64(av_task t);
typedef struct { bool ok; double value; } av_task_result_f64;
static inline av_task av_retain_task_f64(av_task t) { av_hold(av_owner(t));return t; }
static inline void av_release_task_f64(av_task t) { av_drop(av_owner(t)); }
double av_await_f64(av_task t);
av_task_result_f64 av_try_await_f64(av_task t);
typedef struct { bool ok; bool value; } av_task_result_bool;
static inline av_task av_retain_task_bool(av_task t) { av_hold(av_owner(t));return t; }
static inline void av_release_task_bool(av_task t) { av_drop(av_owner(t)); }
bool av_await_bool(av_task t);
av_task_result_bool av_try_await_bool(av_task t);
uint64_t av_memory_live(void);
uint64_t av_memory_peak(void);
static inline av_sqlite av_retain_sqlite(av_sqlite db) {av_hold(av_owner(db));return db;}
static inline void av_release_sqlite(av_sqlite db) {av_drop(av_owner(db));}
static inline av_stmt av_retain_stmt(av_stmt st) {av_hold(av_owner(st));return st;}
static inline void av_release_stmt(av_stmt st) {av_drop(av_owner(st));}
typedef struct av_sql_session *av_sql_session;
typedef struct av_sql_cursor *av_sql_rows;
static inline av_sql_session av_retain_sql_session(av_sql_session s){av_hold(av_owner(s));return s;}
static inline void av_release_sql_session(av_sql_session s){av_drop(av_owner(s));}
static inline av_sql_rows av_retain_sql_rows(av_sql_rows r){av_hold(av_owner(r));return r;}
static inline void av_release_sql_rows(av_sql_rows r){av_drop(av_owner(r));}
av_sql_session av_sql_open(const char *driver,const char *conn);
void av_sql_begin(av_sql_session s);
void av_sql_commit(av_sql_session s);
void av_sql_rollback(av_sql_session s);
uint64_t av_sql_exec0(av_sql_session s,const char *q);
uint64_t av_sql_exec(av_sql_session s,const char *q,const char *a);
uint64_t av_sql_exec2(av_sql_session s,const char *q,const char *a,const char *b);
uint64_t av_sql_exec3(av_sql_session s,const char *q,const char *a,const char *b,const char *c);
uint64_t av_sql_exec4(av_sql_session s,const char *q,const char *a,const char *b,const char *c,const char *d);
av_sql_rows av_sql_query0(av_sql_session s,const char *q);
av_sql_rows av_sql_query(av_sql_session s,const char *q,const char *a);
av_sql_rows av_sql_query2(av_sql_session s,const char *q,const char *a,const char *b);
av_sql_rows av_sql_query3(av_sql_session s,const char *q,const char *a,const char *b,const char *c);
av_sql_rows av_sql_query4(av_sql_session s,const char *q,const char *a,const char *b,const char *c,const char *d);
const char *av_sql_scalar0(av_sql_session s,const char *q);
const char *av_sql_scalar(av_sql_session s,const char *q,const char *a);
const char *av_sql_scalar2(av_sql_session s,const char *q,const char *a,const char *b);
const char *av_sql_scalar3(av_sql_session s,const char *q,const char *a,const char *b,const char *c);
const char *av_sql_scalar4(av_sql_session s,const char *q,const char *a,const char *b,const char *c,const char *d);
bool av_sql_step(av_sql_rows r);
uint64_t av_sql_columns(av_sql_rows r);
bool av_sql_is_null(av_sql_rows r,uint64_t i);
const char *av_sql_text(av_sql_rows r,uint64_t i);
av_stmt av_sqlite_prepare(av_sqlite db,const char *sql);
void av_sqlite_bind_str(av_stmt st,uint64_t i,const char *v);
void av_sqlite_bind_i64(av_stmt st,uint64_t i,int64_t v);
void av_sqlite_bind_u64(av_stmt st,uint64_t i,uint64_t v);
void av_sqlite_bind_f64(av_stmt st,uint64_t i,double v);
void av_sqlite_bind_null(av_stmt st,uint64_t i);
void av_sqlite_reset(av_stmt st);
bool av_sqlite_step(av_stmt st);
uint64_t av_sqlite_execute(av_stmt st);
uint64_t av_sqlite_column_count(av_stmt st);
bool av_sqlite_column_is_null(av_stmt st,uint64_t i);
const char *av_sqlite_column_str(av_stmt st,uint64_t i);
int64_t av_sqlite_column_i64(av_stmt st,uint64_t i);
uint64_t av_sqlite_column_u64(av_stmt st,uint64_t i);
double av_sqlite_column_f64(av_stmt st,uint64_t i);
av_sqlite av_sqlite_open(const char *path);
uint64_t av_sqlite_exec(av_sqlite db,const char *q,const char *param);
uint64_t av_sqlite_exec0(av_sqlite db,const char *q);
const char *av_sqlite_scalar(av_sqlite db,const char *q,const char *param);
const char *av_sqlite_scalar0(av_sqlite db,const char *q);
void av_sqlite_begin(av_sqlite db);
void av_sqlite_commit(av_sqlite db);
void av_sqlite_rollback(av_sqlite db);
uint64_t av_dict_len(av_dict d);
bool av_dict_has(av_dict d,const char *key);
bool av_dict_remove(av_dict d,const char *key);
static inline av_dict av_retain_dict_u64(av_dict d) { av_hold(av_owner(d));return d; }
static inline void av_release_dict_u64(av_dict d) { av_drop(av_owner(d)); }
av_dict av_dict_u64(void);
void av_dict_put_u64(av_dict d,const char *key,uint64_t value);
uint64_t av_dict_get_u64(av_dict d,const char *key);
uint64_t av_dict_get_or_u64(av_dict d,const char *key,uint64_t fallback);
static inline av_dict av_retain_dict_i64(av_dict d) { av_hold(av_owner(d));return d; }
static inline void av_release_dict_i64(av_dict d) { av_drop(av_owner(d)); }
av_dict av_dict_i64(void);
void av_dict_put_i64(av_dict d,const char *key,int64_t value);
int64_t av_dict_get_i64(av_dict d,const char *key);
int64_t av_dict_get_or_i64(av_dict d,const char *key,int64_t fallback);
static inline av_dict av_retain_dict_f64(av_dict d) { av_hold(av_owner(d));return d; }
static inline void av_release_dict_f64(av_dict d) { av_drop(av_owner(d)); }
av_dict av_dict_f64(void);
void av_dict_put_f64(av_dict d,const char *key,double value);
double av_dict_get_f64(av_dict d,const char *key);
double av_dict_get_or_f64(av_dict d,const char *key,double fallback);
static inline av_dict av_retain_dict_bool(av_dict d) { av_hold(av_owner(d));return d; }
static inline void av_release_dict_bool(av_dict d) { av_drop(av_owner(d)); }
av_dict av_dict_bool(void);
void av_dict_put_bool(av_dict d,const char *key,bool value);
bool av_dict_get_bool(av_dict d,const char *key);
bool av_dict_get_or_bool(av_dict d,const char *key,bool fallback);
static inline av_dict av_retain_dict_str(av_dict d) { av_hold(av_owner(d));return d; }
static inline void av_release_dict_str(av_dict d) { av_drop(av_owner(d)); }
av_dict av_dict_str(void);
void av_dict_put_str(av_dict d,const char *key,const char * value);
const char * av_dict_get_str(av_dict d,const char *key);
const char * av_dict_get_or_str(av_dict d,const char *key,const char * fallback);
static inline av_str av_borrow(const char *s) { return (av_str){s,NULL}; }
static inline av_str av_take_str(const char *s) { return (av_str){s,av_owner(s)}; }
static inline av_str av_retain_str(av_str s) { av_hold(s.owner); return s; }
static inline void av_release_str(av_str s) { av_drop(s.owner); }
static inline av_u64s av_retain_u64s(av_u64s a) { av_hold(av_owner(a.data)); return a; }
static inline av_f64s av_retain_f64s(av_f64s a) { av_hold(av_owner(a.data)); return a; }
static inline void av_release_u64s(av_u64s a) { av_drop(av_owner(a.data)); }
static inline void av_release_f64s(av_f64s a) { av_drop(av_owner(a.data)); }
char *av_copy(const char *s);
void av_print(const char *s);
static inline void av_print_bool(bool b) { av_print(b?"true":"false"); }
const char *av_read_stdin(uint64_t max);
void av_print_u64(uint64_t u);
void av_print_i64(int64_t i);
static inline int64_t av_to_i64(uint64_t u) { if(u>INT64_MAX) av_fail("signed conversion overflow");return (int64_t)u; }
static inline uint64_t av_to_u64(int64_t i) { if(i<0) av_fail("unsigned conversion overflow");return (uint64_t)i; }
static inline int64_t av_iadd(int64_t a,int64_t b) { int64_t r;if(__builtin_add_overflow(a,b,&r))av_fail("signed addition overflow");return r; }
static inline int64_t av_isub(int64_t a,int64_t b) { int64_t r;if(__builtin_sub_overflow(a,b,&r))av_fail("signed subtraction overflow");return r; }
static inline int64_t av_imul(int64_t a,int64_t b) { int64_t r;if(__builtin_mul_overflow(a,b,&r))av_fail("signed multiplication overflow");return r; }
static inline int64_t av_ineg(int64_t a) { if(a==INT64_MIN)av_fail("signed negation overflow");return -a; }
static inline int64_t av_idiv(int64_t a,int64_t b) { if(!b||(a==INT64_MIN&&b==-1))av_fail("signed division invalid");return a/b; }
static inline int64_t av_imod(int64_t a,int64_t b) { if(!b||(a==INT64_MIN&&b==-1))av_fail("signed remainder invalid");return a%b; }
void av_print_f64(double d);
void av_write(const char *s);
void av_write_u64(uint64_t u);
void av_write_i64(int64_t i);
void av_write_f64(double d);
static inline void av_write_bool(bool b) { av_write(b?"true":"false"); }
const char *av_input(const char *prompt);
static inline const char *av_input0(void) { return av_input(""); }
static inline void av_assert(bool ok,const char *msg) { if(!ok)av_fail(msg); }
static inline void av_assert0(bool ok) { av_assert(ok,"assertion failed"); }
const char *av_arg(uint64_t n);
uint64_t av_argc(void);
const char *av_env(const char *s);
const char *av_concat(const char *a, const char *b);
uint64_t av_length(const char *a);
const char *av_to_str(uint64_t n);
uint64_t av_parse_u64(const char *s);
uint64_t av_div(uint64_t a, uint64_t b);
uint64_t av_mod(uint64_t a, uint64_t b);
/* Constant divisors now reach the C optimizer; the zero check remains intact. */
static inline uint64_t av_fast_div(uint64_t a,uint64_t b) {
    if(!b) av_fail("division by zero"); return a/b;
}
static inline uint64_t av_fast_mod(uint64_t a,uint64_t b) {
    if(!b) av_fail("division by zero"); return a%b;
}
const char *av_read_file(const char *p);
void av_write_file(const char *p, const char *data);
av_u64s av_array_u64(uint64_t n);
av_f64s av_array_f64(uint64_t n);
/* Internal: fill every element before publishing; not a language builtin. */
av_u64s av_array_u64_overwrite(uint64_t n);
av_f64s av_array_f64_overwrite(uint64_t n);
static inline uint64_t av_get_u64(av_u64s a,uint64_t i) { if(i>=a.len) av_fail("array index out of bounds"); return a.data[i]; }
static inline double av_get_f64(av_f64s a,uint64_t i) { if(i>=a.len) av_fail("array index out of bounds"); return a.data[i]; }
static inline void av_set_u64(av_u64s a,uint64_t i,uint64_t v) { if(i>=a.len) av_fail("array index out of bounds"); a.data[i]=v; }
static inline void av_set_f64(av_f64s a,uint64_t i,double v) { if(i>=a.len) av_fail("array index out of bounds"); a.data[i]=v; }
static inline uint64_t av_size_u64(av_u64s a) { return a.len; }
static inline uint64_t av_size_f64(av_f64s a) { return a.len; }
uint64_t av_db_exec(const char *driver,const char *conn,const char *q,const char *param);
const char *av_db_scalar(const char *driver,const char *conn,const char *q,const char *param);
uint64_t av_db_exec0(const char *driver,const char *conn,const char *q);
const char *av_db_scalar0(const char *driver,const char *conn,const char *q);
const char *av_db_command(const char *driver,const char *conn,const char *query);
/* RC3 standard library */
bool av_str_contains(const char *, const char *);
bool av_str_starts(const char *, const char *);
bool av_str_ends(const char *, const char *);
uint64_t av_str_find(const char *, const char *);
const char * av_str_slice(const char *, uint64_t, uint64_t);
const char * av_str_lower(const char *);
const char * av_str_upper(const char *);
const char * av_str_trim(const char *);
const char * av_str_repeat(const char *, uint64_t);
const char * av_str_replace(const char *, const char *, const char *);
int64_t av_parse_i64(const char *);
const char * av_i64_str(int64_t);
double av_parse_f64(const char *);
const char * av_f64_str(double);
bool av_finite(double);
double av_u64_f64(uint64_t);
double av_i64_f64(int64_t);
uint64_t av_f64_u64(double);
int64_t av_f64_i64(double);
double av_math_sqrt(double);
double av_math_log(double);
double av_math_exp(double);
double av_math_sin(double);
double av_math_cos(double);
double av_math_tan(double);
double av_math_floor(double);
double av_math_ceil(double);
double av_math_round(double);
double av_math_abs(double);
double av_math_pow(double, double);
double av_math_atan2(double, double);
double av_math_pi(void);
uint64_t av_bit_count(uint64_t);
uint64_t av_bit_clz(uint64_t);
uint64_t av_bit_ctz(uint64_t);
static inline uint64_t av_fast_bit_count(uint64_t n) {return (uint64_t)__builtin_popcountll(n);}
static inline uint64_t av_fast_bit_clz(uint64_t n) {return n?(uint64_t)__builtin_clzll(n):64;}
static inline uint64_t av_fast_bit_ctz(uint64_t n) {return n?(uint64_t)__builtin_ctzll(n):64;}
void av_fill_u64(av_u64s, uint64_t);
av_u64s av_slice_u64(av_u64s, uint64_t, uint64_t);
av_u64s av_clone_u64(av_u64s);
void av_sort_u64(av_u64s);
uint64_t av_sum_u64(av_u64s);
void av_fill_f64(av_f64s, double);
av_f64s av_slice_f64(av_f64s, uint64_t, uint64_t);
av_f64s av_clone_f64(av_f64s);
void av_sort_f64(av_f64s);
double av_sum_f64(av_f64s);
uint64_t av_search_u64(av_u64s, uint64_t);
uint64_t av_lower_bound_u64(av_u64s, uint64_t);
uint64_t av_upper_bound_u64(av_u64s, uint64_t);
double av_dot_f64(av_f64s, av_f64s);
bool av_file_exists(const char *);
bool av_dir_exists(const char *);
bool av_dir_create(const char *);
bool av_file_remove(const char *);
uint64_t av_file_size(const char *);
void av_file_append(const char *, const char *);
const char * av_path_join(const char *, const char *);
const char * av_cwd(void);
const char * av_os_name(void);
const char * av_arch_name(void);
uint64_t av_unix_ms(void);
uint64_t av_monotonic_ns(void);
uint64_t av_cpu_count(void);
void av_sleep_ms(uint64_t);
bool av_json_valid(const char *);
const char * av_json_quote(const char *);
const char * av_json_string(const char *);
const char * av_json_kind(const char *);
bool av_json_has(const char *, const char *);
const char * av_json_get(const char *, const char *);
const char * av_json_index(const char *, uint64_t);
uint64_t av_json_length(const char *);
av_f64s av_json_f64_array(const char *);
const char * av_http_get(const char *, const char *, uint64_t);
const char * av_http_post_json(const char *, const char *, const char *, uint64_t);
const char * av_llm_chat(const char *, const char *, const char *, const char *, uint64_t);
const char * av_ollama_chat(const char *, const char *, const char *, uint64_t);
av_f64s av_llm_embed(const char *, const char *, const char *, const char *, uint64_t);
av_f64s av_ollama_embed(const char *, const char *, const char *, uint64_t);
#endif
)AEVRIX_SRC";
inline constexpr const char* av_runtime_c = R"AEVRIX_SRC(#include "av_runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include <errno.h>
#include <limits.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif

static int av_arg_count;
static char **av_arg_values;
/* Exact, deterministic reference counting for managed values. User code cannot
 * construct raw pointers or cycles in the supported types. The arena list is
 * only a termination/fatal-error safety net and DB scratch-scope mechanism. */
struct av_block {
    struct av_block *prev,*next;
    size_t refs,bytes;
    av_finalizer finalize;
    max_align_t alignment;
};
static av_block *av_allocs;
static av_allocate_fn av_custom_allocate;
static av_deallocate_fn av_custom_deallocate;
static void *av_allocator_context;
static bool av_initialized, av_ever_allocated;
bool av_configure_allocator(av_allocate_fn allocate,av_deallocate_fn deallocate,void *context){
    if(av_initialized||av_ever_allocated||((allocate==NULL)!=(deallocate==NULL)))return false;
    av_custom_allocate=allocate;av_custom_deallocate=deallocate;av_allocator_context=context;return true;
}
static size_t av_memory_used,av_peak;
static size_t av_memory_limit=512u*1024u*1024u;
uint64_t av_depth_limit=1024;
#ifdef AV_ENABLE_TASKS
_Thread_local uint64_t av_depth;
static _Thread_local jmp_buf *av_worker_handler;
static _Thread_local const char **av_worker_message;
void av_task_error_scope(jmp_buf *handler,const char **message){av_worker_handler=handler;av_worker_message=message;av_depth=0;}
#else
uint64_t av_depth;
#endif
av_block *av_owner(const void *p) {return p?((av_block *)p)-1:NULL;}
static void av_free_block(av_block *b) {
    if(b->prev)b->prev->next=b->next;else av_allocs=b->next;
    if(b->next)b->next->prev=b->prev;
    av_memory_used-=b->bytes;
    if(b->finalize)b->finalize(b+1);
    if(av_custom_deallocate)av_custom_deallocate(b,av_allocator_context);else free(b);
}
static bool av_cleaning;
bool av_is_cleaning(void){return av_cleaning;}
static void av_cleanup(void) { av_cleaning=true;while(av_allocs)av_free_block(av_allocs); }
void av_hold(av_block *b) { if(b){if(b->refs==SIZE_MAX)av_fail("reference count overflow");++b->refs;} }
void av_drop(av_block *b) { if(b){if(!b->refs)av_fail("reference count underflow");if(--b->refs==0)av_free_block(b);} }
void av_set_finalizer(void *p,av_finalizer fn) { av_owner(p)->finalize=fn; }
av_block *av_scope_mark(void) {return av_allocs;}
void av_scope_cleanup(av_block *mark,const void *keep) {
    av_block *ret=keep?av_owner(keep):NULL;
    for(av_block *b=av_allocs;b!=mark;){
        if(!b)av_fail("invalid runtime scratch scope");
        av_block *next=b->next;
        if(b!=ret)av_drop(b);
        b=next;
    }
}
uint64_t av_memory_live(void){return av_memory_used;}
uint64_t av_memory_peak(void){return av_peak;}
void av_enter(void){av_fast_enter();}
void av_leave(void){av_fast_leave();}
void av_init(int argc,char **argv) {
    av_initialized=true;av_arg_count=argc; av_arg_values=argv;
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    if (atexit(av_cleanup)!=0) av_fail("cannot register cleanup");
    const char *limit=getenv("AEVRIX_MEMORY_LIMIT");
    if(limit&&*limit) {
        uint64_t n=av_parse_u64(limit);
        if(n>SIZE_MAX||n<1024) av_fail("invalid memory limit");
        av_memory_limit=(size_t)n;
    }
    const char *depth=getenv("AEVRIX_MAX_CALL_DEPTH");
    if(depth&&*depth){uint64_t n=av_parse_u64(depth);if(n<1||n>4096)av_fail("invalid call depth limit");av_depth_limit=n;}
}
_Noreturn void av_fail(const char *msg) {
#ifdef AV_ENABLE_TASKS
    if(av_worker_handler){*av_worker_message=msg;longjmp(*av_worker_handler,1);}
#endif
    fprintf(stderr,"Aevrix runtime: %s\n",msg); exit(1); }
static void *av_alloc_impl(size_t size,bool zero_payload) {
    if(!size)size=1;
    if(size>SIZE_MAX-sizeof(av_block)||size+sizeof(av_block)>av_memory_limit-av_memory_used) av_fail("memory budget exceeded");
    size_t bytes=size+sizeof(av_block);
    av_ever_allocated=true;
    av_block *b=av_custom_allocate?av_custom_allocate(bytes,av_allocator_context):(zero_payload?calloc(1,bytes):malloc(bytes));
    if(b&&av_custom_allocate){
        if((uintptr_t)b%_Alignof(max_align_t)){av_custom_deallocate(b,av_allocator_context);av_fail("allocator returned misaligned memory");}
        memset(b,0,bytes);
    }
    if(!b)av_fail("allocation failed");
    // The metadata must always be initialized, even for fully overwritten payloads.
    if(!zero_payload&&!av_custom_allocate)memset(b,0,sizeof *b);
    av_memory_used+=bytes;if(av_memory_used>av_peak)av_peak=av_memory_used;
    b->refs=1;b->bytes=bytes;b->next=av_allocs;if(av_allocs)av_allocs->prev=b;av_allocs=b;
    return b+1;
}
void *av_alloc(size_t size){return av_alloc_impl(size,true);}
/* Internal text producers overwrite exactly length bytes before publication.
 * Custom allocator blocks still receive the original complete zero fill. */
char *av_text_overwrite(size_t length){
    if(length==SIZE_MAX)av_fail("string too large");
    char *p=av_alloc_impl(length+1,false);p[length]=0;return p;
}
char *av_copy(const char *s) {
    size_t n=strlen(s); if (n==SIZE_MAX) av_fail("string too large");
    char *p=av_alloc_impl(n+1,false); memcpy(p,s,n+1); return p;
}
void av_print(const char *s) { if (puts(s)==EOF) av_fail("stdout write failed"); }
void av_print_i64(int64_t i) { if (printf("%" PRId64 "\n",i)<0) av_fail("stdout write failed"); }
void av_print_u64(uint64_t u) { if (printf("%" PRIu64 "\n",u)<0) av_fail("stdout write failed"); }
void av_print_f64(double d) { if (printf("%.17g\n",d)<0) av_fail("stdout write failed"); }
void av_write(const char *s) { if (fputs(s,stdout)==EOF) av_fail("stdout write failed"); }
void av_write_u64(uint64_t u) { if (printf("%" PRIu64,u)<0) av_fail("stdout write failed"); }
void av_write_i64(int64_t i) { if (printf("%" PRId64,i)<0) av_fail("stdout write failed"); }
void av_write_f64(double d) { if (printf("%.17g",d)<0) av_fail("stdout write failed"); }
const char *av_input(const char *prompt) {
    av_write(prompt);if(fflush(stdout)==EOF)av_fail("stdout flush failed");
    // Bounded line read: one physical line, stripping LF and optional CR.
    // A CR counts towards the limit. No implicit truncation or NUL input.
    char buf[65537];size_t n=0;int c;
    while((c=fgetc(stdin))!=EOF&&c!='\n'){
        if(c==0)av_fail("stdin contains NUL");
        if(n==65536)av_fail("input line exceeds 65536 bytes");
        buf[n++]=(char)c;
    }
    if(ferror(stdin))av_fail("stdin read failed");
    if(c=='\n'&&n&&buf[n-1]=='\r')--n;
    buf[n]=0;return av_copy(buf);
}
const char *av_arg(uint64_t n) { if (n >= (uint64_t)av_arg_count) av_fail("argument index out of bounds"); return av_arg_values[n]; }
uint64_t av_argc(void) { return (uint64_t)av_arg_count; }
const char *av_env(const char *s) { const char *v=getenv(s); return v?v:""; }
uint64_t av_length(const char *a) { return strlen(a); }
const char *av_concat(const char *a,const char *b) {
    size_t x=strlen(a),y=strlen(b);
    if (x==SIZE_MAX || y>SIZE_MAX-x-1) av_fail("string too large");
    char *s=av_alloc_impl(x+y+1,false); memcpy(s,a,x); memcpy(s+x,b,y+1); return s;
}
const char *av_to_str(uint64_t n) { char s[32]; snprintf(s,sizeof s,"%" PRIu64,n); return av_copy(s); }
uint64_t av_parse_u64(const char *s) {
    if (!*s) av_fail("invalid u64");
    uint64_t n=0;
    for (;*s;s++) { if (*s<'0'||*s>'9'||n>(UINT64_MAX-(unsigned)(*s-'0'))/10) av_fail("invalid u64"); n=n*10+(unsigned)(*s-'0'); }
    return n;
}
av_parse_u64_result av_try_parse_u64(const char *s){
    if(!*s)return (av_parse_u64_result){false,0};
    uint64_t n=0;for(;*s;s++){
        if(*s<'0'||*s>'9'||n>(UINT64_MAX-(unsigned)(*s-'0'))/10)return (av_parse_u64_result){false,0};
        n=n*10+(unsigned)(*s-'0');
    }return (av_parse_u64_result){true,n};
}
av_parse_i64_result av_try_parse_i64(const char *s){
    bool neg=*s=='-';if(neg||*s=='+')++s;
    av_parse_u64_result r=av_try_parse_u64(s);uint64_t lim=neg?UINT64_C(9223372036854775808):INT64_MAX;
    if(!r.ok||r.value>lim)return (av_parse_i64_result){false,0};
    return (av_parse_i64_result){true,neg?(r.value==lim?INT64_MIN:-(int64_t)r.value):(int64_t)r.value};
}
uint64_t av_div(uint64_t a,uint64_t b) { return av_fast_div(a,b); }
uint64_t av_mod(uint64_t a,uint64_t b) { return av_fast_mod(a,b); }
const char *av_read_file(const char *p) {
    FILE *f=fopen(p,"rb"); if (!f) av_fail("cannot open file");
    if (fseek(f,0,SEEK_END)) { fclose(f); av_fail("cannot seek file"); }
    long n=ftell(f);
    if (n<0 || (uintmax_t)n>SIZE_MAX-1 || fseek(f,0,SEEK_SET)) { fclose(f); av_fail("cannot size file"); }
    char *s=av_text_overwrite((size_t)n);
    size_t got=fread(s,1,(size_t)n,f); int bad=ferror(f); fclose(f);
    if (bad || got!=(size_t)n || memchr(s,0,got)) av_fail("failed to read text file or embedded NUL");
    return s;
}
void av_write_file(const char *p,const char *s) {
    FILE *f=fopen(p,"wb"); if (!f) av_fail("cannot open file for writing");
    size_t n=strlen(s); size_t written=fwrite(s,1,n,f); int bad=fclose(f);
    if (written!=n || bad) av_fail("file write failed");
}
av_u64s av_array_u64(uint64_t n) {
    if (n>SIZE_MAX/sizeof(uint64_t)) av_fail("array too large");
    return (av_u64s){av_alloc((size_t)n*sizeof(uint64_t)),(size_t)n};
}
av_f64s av_array_f64(uint64_t n) {
    if (n>SIZE_MAX/sizeof(double)) av_fail("array too large");
    return (av_f64s){av_alloc((size_t)n*sizeof(double)),(size_t)n};
}
/* Only compiler/runtime paths that fill every numeric element before
 * publication may use these helpers. The language's array constructors
 * remain zero-initialized; custom allocator zeroing remains unchanged. */
av_u64s av_array_u64_overwrite(uint64_t n) {
    if(n>SIZE_MAX/sizeof(uint64_t))av_fail("array too large");
    return (av_u64s){av_alloc_impl((size_t)n*sizeof(uint64_t),false),(size_t)n};
}
av_f64s av_array_f64_overwrite(uint64_t n) {
    if(n>SIZE_MAX/sizeof(double))av_fail("array too large");
    return (av_f64s){av_alloc_impl((size_t)n*sizeof(double),false),(size_t)n};
}
const char *av_read_stdin(uint64_t max) {
    if (max>SIZE_MAX-1 || max>16777216) av_fail("stdin limit exceeds 16 MiB");
    char *buf=av_text_overwrite((size_t)max); size_t n=fread(buf,1,(size_t)max,stdin);
    if(ferror(stdin)||memchr(buf,0,n)) av_fail("stdin read failed or contains NUL");
    if(n==(size_t)max && fgetc(stdin)!=EOF) av_fail("stdin exceeds requested limit");
    if(ferror(stdin)) av_fail("stdin read failed"); return buf;
}
)AEVRIX_SRC";
inline constexpr const char* av_db_c = R"AEVRIX_SRC(#define _POSIX_C_SOURCE 200809L
/* Platform-native client loading. No DB development headers required. */
#include "av_runtime.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>
#else
#include <dlfcn.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <time.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <limits.h>
#include <inttypes.h>
#include <errno.h>
#include <math.h>

typedef struct { uint64_t count; const char *text; } db_result;
static bool absolute_path(const char *p) {
#ifdef _WIN32
    return (p[0] && p[1] && p[1]==':' && (p[2]=='\\'||p[2]=='/')) || (p[0]=='\\'&&p[1]=='\\');
#else
    return p[0]=='/';
#endif
}
static void *open_lib(const char *name,bool explicit_path) {
#ifdef _WIN32
    return (void*)LoadLibraryExA(name,NULL,LOAD_LIBRARY_SEARCH_DEFAULT_DIRS|(explicit_path?LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR:0));
#else
    (void)explicit_path;return dlopen(name,RTLD_NOW|RTLD_LOCAL);
#endif
}
static void close_lib(void *lib) {
#ifdef _WIN32
    FreeLibrary((HMODULE)lib);
#else
    dlclose(lib);
#endif
}
static void *load_lib(const char **names,const char *env) {
    const char *path=av_env(env);
    if(*path) {if(!absolute_path(path)) av_fail("database library override must be absolute");void *p=open_lib(path,true);if(p)return p;av_fail("cannot load configured database library");}
    for (;*names;names++) { void *p=open_lib(*names,false); if (p) return p; }
    av_fail("database client library not installed or loadable");
}
static void load_symbol(void *lib,const char *name,void *out,size_t size) {
#ifdef _WIN32
    FARPROC p=GetProcAddress((HMODULE)lib,name);
#else
    void *p=dlsym(lib,name);
#endif
    if (!p || size!=sizeof p) av_fail("database client ABI unavailable");
    memcpy(out,&p,size);
}
#define LOAD(ret,name,args) ret (*name) args; load_symbol(lib,#name,&name,sizeof name)
static const char *copy_text(const char *p,size_t n) {
    if (!p || n==SIZE_MAX || memchr(p,0,n)) av_fail("NULL or binary result cannot be represented as str");
    char *s=av_alloc(n+1); memcpy(s,p,n); return s;
}
typedef struct sqlite3 sqlite3;
typedef struct sqlite3_stmt sqlite3_stmt;
struct av_sqlite_session {
    void *lib;sqlite3 *db;sqlite3_stmt *active;
    int (*open)(const char*,sqlite3**,int,const char*);
    int (*close)(sqlite3*);
    int (*busy_timeout)(sqlite3*,int);
    int (*prepare)(sqlite3*,const char*,int,sqlite3_stmt**,const char**);
    int (*bind_count)(sqlite3_stmt*);
    int (*bind_text)(sqlite3_stmt*,int,const char*,int,void(*)(void*));
    int (*bind_int64)(sqlite3_stmt*,int,int64_t);
    int (*bind_double)(sqlite3_stmt*,int,double);
    int (*bind_null)(sqlite3_stmt*,int);
    int (*reset)(sqlite3_stmt*);
    int (*clear_bindings)(sqlite3_stmt*);
    int64_t (*column_int64)(sqlite3_stmt*,int);
    double (*column_double)(sqlite3_stmt*,int);
    int (*step)(sqlite3_stmt*);
    int (*finalize)(sqlite3_stmt*);
    const unsigned char *(*column_text)(sqlite3_stmt*,int);
    int (*column_bytes)(sqlite3_stmt*,int);
    int (*column_count)(sqlite3_stmt*);
    int (*column_type)(sqlite3_stmt*,int);
    int (*readonly)(sqlite3_stmt*);
    int64_t (*total_changes)(sqlite3*);
};
static void sqlite_cleanup(void *raw) {
    av_sqlite s=raw;
    if(s->active&&s->finalize)s->finalize(s->active);
    if(s->db&&s->close)s->close(s->db);
    if(s->lib)close_lib(s->lib);
}
#define SQLITE_LOAD(field,symbol) load_symbol(s->lib,#symbol,&s->field,sizeof s->field)
av_sqlite av_sqlite_open(const char *path) {
    const char *libs[]={"sqlite3.dll","libsqlite3-0.dll","libsqlite3.so.0","libsqlite3.so","libsqlite3.dylib","/usr/lib/libsqlite3.dylib",NULL};
    av_sqlite s=av_alloc(sizeof *s);av_set_finalizer(s,sqlite_cleanup);
    s->lib=load_lib(libs,"AEVRIX_SQLITE_LIBRARY");
    SQLITE_LOAD(open,sqlite3_open_v2);SQLITE_LOAD(close,sqlite3_close);
    SQLITE_LOAD(busy_timeout,sqlite3_busy_timeout);SQLITE_LOAD(prepare,sqlite3_prepare_v2);
    SQLITE_LOAD(bind_count,sqlite3_bind_parameter_count);SQLITE_LOAD(bind_text,sqlite3_bind_text);
    SQLITE_LOAD(bind_int64,sqlite3_bind_int64);SQLITE_LOAD(bind_double,sqlite3_bind_double);
    SQLITE_LOAD(bind_null,sqlite3_bind_null);SQLITE_LOAD(reset,sqlite3_reset);
    SQLITE_LOAD(clear_bindings,sqlite3_clear_bindings);SQLITE_LOAD(column_int64,sqlite3_column_int64);
    SQLITE_LOAD(column_double,sqlite3_column_double);
    SQLITE_LOAD(step,sqlite3_step);SQLITE_LOAD(finalize,sqlite3_finalize);
    SQLITE_LOAD(column_text,sqlite3_column_text);SQLITE_LOAD(column_bytes,sqlite3_column_bytes);
    SQLITE_LOAD(column_count,sqlite3_column_count);SQLITE_LOAD(column_type,sqlite3_column_type);
    SQLITE_LOAD(readonly,sqlite3_stmt_readonly);SQLITE_LOAD(total_changes,sqlite3_total_changes64);
    if(s->open(path,&s->db,0x00000002|0x00000004|0x00010000,NULL)!=0)av_fail("SQLite connection failed");
    const char *v=av_env("AEVRIX_SQLITE_BUSY_MS");uint64_t ms=*v?av_parse_u64(v):5000;
    if(ms>300000||s->busy_timeout(s->db,(int)ms))av_fail("SQLite busy timeout invalid");
    return s;
}
static db_result sqlite_session_run(av_sqlite s,const char *q,const char *p,bool scalar) {
    if(strlen(q)>16777216||(p&&strlen(p)>16777216))av_fail("SQL exceeds 16 MiB");
    if(s->active)av_fail("SQLite session already executing");
    const char *tail=NULL;
    if(s->prepare(s->db,q,-1,&s->active,&tail)!=0||!s->active)av_fail("SQLite prepare failed");
    sqlite3_stmt *st=s->active;
    while(tail&&isspace((unsigned char)*tail))tail++;
    if(tail&&*tail)av_fail("only one SQL statement is supported");
    if(s->bind_count(st)!=(p?1:0))av_fail("SQLite parameter count mismatch");
    if(p&&s->bind_text(st,1,p,(int)strlen(p),NULL))av_fail("SQLite binding failed");
    if((s->column_count(st)>0)!=scalar||(scalar&&!s->readonly(st)))av_fail("SQLite query result type mismatch");
    db_result r={0,NULL};int64_t before=s->total_changes(s->db);
    int status=s->step(st);
    if(scalar){
        if(status!=100)av_fail("SQLite result is empty or failed");
        int kind=s->column_type(st,0);
        if(kind==5||kind==4)av_fail("SQLite result is empty, NULL, binary or failed");
        const unsigned char *v=s->column_text(st,0);int n=s->column_bytes(st,0);
        r.text=copy_text((const char*)v,(size_t)n);
    }else{
        if(status!=101)av_fail("SQLite statement failed");
        int64_t after=s->total_changes(s->db);
        if(before<0||after<before)av_fail("SQLite invalid affected-row count");
        r.count=(uint64_t)(after-before);
    }
    int finalized=s->finalize(st);s->active=NULL;
    if(finalized)av_fail("SQLite statement finalize failed");
    return r;
}
uint64_t av_sqlite_exec(av_sqlite s,const char *q,const char *p){return sqlite_session_run(s,q,p,false).count;}
uint64_t av_sqlite_exec0(av_sqlite s,const char *q){return sqlite_session_run(s,q,NULL,false).count;}
const char *av_sqlite_scalar(av_sqlite s,const char *q,const char *p){return sqlite_session_run(s,q,p,true).text;}
const char *av_sqlite_scalar0(av_sqlite s,const char *q){return sqlite_session_run(s,q,NULL,true).text;}
void av_sqlite_begin(av_sqlite s){(void)av_sqlite_exec0(s,"BEGIN");}
void av_sqlite_commit(av_sqlite s){(void)av_sqlite_exec0(s,"COMMIT");}
void av_sqlite_rollback(av_sqlite s){(void)av_sqlite_exec0(s,"ROLLBACK");}
/* Statement lifetime independently retains the originating connection. */
struct av_sqlite_statement {
    av_sqlite db;sqlite3_stmt *st;unsigned char *bound;
    int count;int state; /* 0 ready, 1 row, 2 done */
};
static void stmt_cleanup(void *raw) {
    av_stmt a=raw;
    if(a->st)a->db->finalize(a->st);
    free(a->bound);
    if(a->db)av_release_sqlite(a->db);
}
av_stmt av_sqlite_prepare(av_sqlite db,const char *sql) {
    if(strlen(sql)>16777216)av_fail("SQL exceeds 16 MiB");
    av_stmt a=av_alloc(sizeof *a);av_set_finalizer(a,stmt_cleanup);
    a->db=av_retain_sqlite(db);const char *tail=NULL;
    if(db->prepare(db->db,sql,-1,&a->st,&tail)||!a->st)av_fail("SQLite prepare failed");
    while(tail&&isspace((unsigned char)*tail))tail++;
    if(tail&&*tail)av_fail("only one SQL statement is supported");
    a->count=db->bind_count(a->st);
    if(a->count<0||a->count>32766)av_fail("SQLite parameter count exceeds limit");
    if(a->count){
        a->bound=calloc((size_t)a->count,1);
        if(!a->bound)av_fail("SQLite binding allocation failed");
    }
    return a;
}
static int stmt_index(av_stmt a,uint64_t i) {
    if(a->state||!i||i>(uint64_t)a->count)av_fail("SQLite bind requires ready statement and 1-based parameter index");
    return (int)i;
}
static void stmt_bound(av_stmt a,int i,int status) {
    if(status)av_fail("SQLite binding failed");
    a->bound[i-1]=1;
}
void av_sqlite_bind_str(av_stmt a,uint64_t i,const char *v) {
    int index=stmt_index(a,i);size_t n=strlen(v);
    if(n>16777216)av_fail("SQLite text parameter exceeds 16 MiB");
    stmt_bound(a,index,a->db->bind_text(a->st,index,v,(int)n,(void(*)(void*))-1));
}
void av_sqlite_bind_i64(av_stmt a,uint64_t i,int64_t v) {
    int index=stmt_index(a,i);stmt_bound(a,index,a->db->bind_int64(a->st,index,v));
}
void av_sqlite_bind_u64(av_stmt a,uint64_t i,uint64_t v) {
    if(v>INT64_MAX)av_fail("SQLite unsigned value exceeds signed integer range");
    av_sqlite_bind_i64(a,i,(int64_t)v);
}
void av_sqlite_bind_f64(av_stmt a,uint64_t i,double v) {
    if(!isfinite(v))av_fail("SQLite floating parameter must be finite");
    int index=stmt_index(a,i);stmt_bound(a,index,a->db->bind_double(a->st,index,v));
}
void av_sqlite_bind_null(av_stmt a,uint64_t i) {
    int index=stmt_index(a,i);stmt_bound(a,index,a->db->bind_null(a->st,index));
}
void av_sqlite_reset(av_stmt a) {
    if(a->db->reset(a->st)||a->db->clear_bindings(a->st))av_fail("SQLite statement reset failed");
    if(a->count)memset(a->bound,0,(size_t)a->count);
    a->state=0;
}
bool av_sqlite_step(av_stmt a) {
    if(a->state==2)av_fail("SQLite statement must be reset after completion");
    if(!a->state)for(int i=0;i<a->count;i++)if(!a->bound[i])av_fail("SQLite parameter not bound; explicitly bind NULL if intended");
    int rc=a->db->step(a->st);
    if(rc==100){a->state=1;return true;}
    if(rc==101){a->state=2;return false;}
    av_fail("SQLite statement step failed");
}
uint64_t av_sqlite_execute(av_stmt a) {
    if(a->state||a->db->column_count(a->st))av_fail("SQLite execute requires a ready non-row statement");
    int64_t before=a->db->total_changes(a->db->db);
    if(av_sqlite_step(a))av_fail("SQLite execute unexpectedly returned a row");
    int64_t after=a->db->total_changes(a->db->db);
    if(before<0||after<before)av_fail("SQLite invalid affected-row count");
    return (uint64_t)(after-before);
}
uint64_t av_sqlite_column_count(av_stmt a) {return (uint64_t)a->db->column_count(a->st);}
static int stmt_col(av_stmt a,uint64_t i) {
    if(a->state!=1||i>=av_sqlite_column_count(a))av_fail("SQLite column requires a current row and 0-based index");
    return (int)i;
}
bool av_sqlite_column_is_null(av_stmt a,uint64_t i) {return a->db->column_type(a->st,stmt_col(a,i))==5;}
const char *av_sqlite_column_str(av_stmt a,uint64_t i) {
    int c=stmt_col(a,i);
    if(a->db->column_type(a->st,c)!=3)av_fail("SQLite column is not text");
    const unsigned char *v=a->db->column_text(a->st,c);int n=a->db->column_bytes(a->st,c);
    return copy_text((const char *)v,(size_t)n);
}
int64_t av_sqlite_column_i64(av_stmt a,uint64_t i) {
    int c=stmt_col(a,i);
    if(a->db->column_type(a->st,c)!=1)av_fail("SQLite column is not integer");
    return a->db->column_int64(a->st,c);
}
uint64_t av_sqlite_column_u64(av_stmt a,uint64_t i) {return av_to_u64(av_sqlite_column_i64(a,i));}
double av_sqlite_column_f64(av_stmt a,uint64_t i) {
    int c=stmt_col(a,i),t=a->db->column_type(a->st,c);
    if(t!=1&&t!=2)av_fail("SQLite column is not numeric");
    return a->db->column_double(a->st,c);
}
static db_result sqlite_run(const char *conn,const char *q,const char *p,bool scalar) {
    av_sqlite s=av_sqlite_open(conn);db_result r=sqlite_session_run(s,q,p,scalar);
    av_release_sqlite(s);return r;
}
typedef struct pg_conn PGconn;
typedef struct pg_result PGresult;
static db_result postgres_run(const char *conn,const char *q,const char *p,bool scalar) {
    const char *libs[]={"libpq.dll","libpq.so.5","libpq.so","libpq.5.dylib","libpq.dylib",NULL}; void *lib=load_lib(libs,"AEVRIX_POSTGRES_LIBRARY");
    LOAD(PGconn*,PQconnectdb,(const char*));
    LOAD(int,PQstatus,(const PGconn*));
    LOAD(void,PQfinish,(PGconn*));
    LOAD(PGresult*,PQexecParams,(PGconn*,const char*,int,const unsigned int*,const char*const*,const int*,const int*,int));
    LOAD(int,PQresultStatus,(const PGresult*));
    LOAD(int,PQntuples,(const PGresult*));
    LOAD(int,PQnfields,(const PGresult*));
    LOAD(int,PQgetisnull,(const PGresult*,int,int));
    LOAD(char*,PQgetvalue,(const PGresult*,int,int));
    LOAD(int,PQgetlength,(const PGresult*,int,int));
    LOAD(char*,PQcmdTuples,(PGresult*));
    LOAD(void,PQclear,(PGresult*));
    PGconn *db=PQconnectdb(conn); if (!db || PQstatus(db)!=0) av_fail("PostgreSQL connection failed");
    const char *values[]={p};
    PGresult *res=PQexecParams(db,q,p?1:0,NULL,p?values:NULL,NULL,NULL,0);
    if (!res || PQresultStatus(res)!=(scalar?2:1)) av_fail("PostgreSQL query failed or result type mismatch");
    db_result r={0,NULL};
    if (scalar) {
        if (!PQntuples(res)||!PQnfields(res)||PQgetisnull(res,0,0)) av_fail("PostgreSQL result is empty or NULL");
        r.text=copy_text(PQgetvalue(res,0,0),(size_t)PQgetlength(res,0,0));
    } else {
        char *n=PQcmdTuples(res); if (n && *n) r.count=av_parse_u64(n);
    }
    PQclear(res); PQfinish(db); close_lib(lib); return r;
}
/* MySQL/MariaDB: SQL-level server preparation, parameter transported as hex
 * and never interpolated into the SQL statement. Text-only, one parameter.
 * Connection data comes from process environment; conn is database name. */
typedef struct st_mysql MYSQL;
typedef struct st_mysql_res MYSQL_RES;
static const char *hex_set(const char *prefix,const char *v) {
    const char hex[]="0123456789ABCDEF";
    size_t n=strlen(v),a=strlen(prefix);
    if (n>(SIZE_MAX-a-20)/2) av_fail("database parameter too large");
    char *s=av_alloc(a+n*2+20); memcpy(s,prefix,a);
    for(size_t i=0;i<n;i++){unsigned char b=(unsigned char)v[i];s[a+2*i]=hex[b>>4];s[a+2*i+1]=hex[b&15];}
    strcpy(s+a+n*2,"' USING utf8mb4)"); return s;
}
static db_result mysql_run(const char *conn,const char *q,const char *p,bool scalar) {
    const char *libs[]={"libmariadb.dll","libmysql.dll","libmariadb.so.3","libmysqlclient.so.24","libmysqlclient.so.21","libmysqlclient.so","libmariadb.dylib","libmysqlclient.dylib",NULL}; void *lib=load_lib(libs,"AEVRIX_MYSQL_LIBRARY");
    LOAD(MYSQL*,mysql_init,(MYSQL*));
    LOAD(MYSQL*,mysql_real_connect,(MYSQL*,const char*,const char*,const char*,const char*,unsigned int,const char*,unsigned long));
    LOAD(int,mysql_set_character_set,(MYSQL*,const char*));
    LOAD(int,mysql_real_query,(MYSQL*,const char*,unsigned long));
    LOAD(MYSQL_RES*,mysql_store_result,(MYSQL*));
    LOAD(unsigned int,mysql_field_count,(MYSQL*));
    LOAD(char**,mysql_fetch_row,(MYSQL_RES*));
    LOAD(unsigned long*,mysql_fetch_lengths,(MYSQL_RES*));
    LOAD(void,mysql_free_result,(MYSQL_RES*));
    LOAD(unsigned long long,mysql_affected_rows,(MYSQL*));
    LOAD(void,mysql_close,(MYSQL*));
    const char *host=av_env("AEVRIX_MYSQL_HOST"),*user=av_env("AEVRIX_MYSQL_USER"),*pw=av_env("AEVRIX_MYSQL_PASSWORD"),*port=av_env("AEVRIX_MYSQL_PORT");
    uint64_t portnum=*port?av_parse_u64(port):3306;
    if (portnum>65535 || !*user) av_fail("MySQL user or port invalid");
    MYSQL *db=mysql_init(NULL);
    if (!db || !mysql_real_connect(db,*host?host:"127.0.0.1",user,pw,conn,(unsigned int)portnum,NULL,0)) av_fail("MySQL/MariaDB connection failed");
    if (mysql_set_character_set(db,"utf8mb4")) av_fail("MySQL charset setup failed");
    /* PREPARE enforces a single supported SQL statement. */
    const char *prepare=hex_set("SET @av_sql = CONVERT(X'",q);
    if (mysql_real_query(db,prepare,(unsigned long)strlen(prepare)) ||
        mysql_real_query(db,"PREPARE av_stmt FROM @av_sql",strlen("PREPARE av_stmt FROM @av_sql"))) av_fail("MySQL/MariaDB prepare failed");
    if(p) {
        const char *param=hex_set("SET @av_param = CONVERT(X'",p);
        if(mysql_real_query(db,param,(unsigned long)strlen(param))) av_fail("MySQL/MariaDB parameter setup failed");
    }
    const char *exec=p?"EXECUTE av_stmt USING @av_param":"EXECUTE av_stmt";
    if(mysql_real_query(db,exec,(unsigned long)strlen(exec))) av_fail("MySQL/MariaDB execution failed");
    db_result r={0,NULL};
    if(scalar) {
        MYSQL_RES *res=mysql_store_result(db);
        if(!res) av_fail("MySQL/MariaDB result missing");
        char **row=mysql_fetch_row(res); unsigned long *lens=row?mysql_fetch_lengths(res):NULL;
        if(!row||!lens||!row[0]) av_fail("MySQL/MariaDB result empty or NULL");
        r.text=copy_text(row[0],(size_t)lens[0]); mysql_free_result(res);
    } else {
        if(mysql_field_count(db)) av_fail("MySQL/MariaDB expected non-query statement");
        unsigned long long count=mysql_affected_rows(db);
        if(count==ULLONG_MAX) av_fail("MySQL/MariaDB affected-row count unavailable");
        r.count=(uint64_t)count;
    }
    mysql_close(db); close_lib(lib); return r;
}
/* Native persistent SQL connections and forward-only, unbuffered row cursors. */
struct av_sql_session {
    void *lib;PGconn *pg;MYSQL *my;bool busy,transaction;
    void (*pg_close)(PGconn*);
    PGresult *(*pg_exec)(PGconn*,const char*,int,const unsigned int*,const char*const*,const int*,const int*,int);
    int (*pg_send)(PGconn*,const char*,int,const unsigned int*,const char*const*,const int*,const int*,int);
    int (*pg_single)(PGconn*);
    PGresult *(*pg_next)(PGconn*);
    int (*pg_status)(const PGresult*);
    int (*pg_fields)(const PGresult*);
    int (*pg_null)(const PGresult*,int,int);
    char *(*pg_value)(const PGresult*,int,int);
    int (*pg_length)(const PGresult*,int,int);
    char *(*pg_count)(PGresult*);
    void (*pg_clear)(PGresult*);
    void (*my_close)(MYSQL*);
    int (*my_query)(MYSQL*,const char*,unsigned long);
    MYSQL_RES *(*my_use)(MYSQL*);
    unsigned int (*my_fields)(MYSQL*);
    char **(*my_row)(MYSQL_RES*);
    unsigned long *(*my_lengths)(MYSQL_RES*);
    void (*my_free)(MYSQL_RES*);
    unsigned long long (*my_count)(MYSQL*);
    unsigned int (*my_error)(MYSQL*);
    PGresult *pending;
};
struct av_sql_cursor {
    av_sql_session s;PGresult *pg;MYSQL_RES *my;char **row;unsigned long *lengths;
    uint64_t fields;bool done,current,started;
};
static void sql_session_cleanup(void *raw){
    av_sql_session s=raw;if(s->pending&&s->pg_clear)s->pg_clear(s->pending);
    if(s->pg&&s->pg_close)s->pg_close(s->pg);if(s->my&&s->my_close)s->my_close(s->my);if(s->lib)close_lib(s->lib);
}
#define SQL_LOAD(field,symbol) load_symbol(s->lib,#symbol,&s->field,sizeof s->field)
av_sql_session av_sql_open(const char *driver,const char *conn){
    av_sql_session s=av_alloc(sizeof *s);av_set_finalizer(s,sql_session_cleanup);
    if(!strcmp(driver,"postgres")||!strcmp(driver,"postgresql")){
        const char *libs[]={"libpq.dll","libpq.so.5","libpq.so","libpq.5.dylib","libpq.dylib",NULL};s->lib=load_lib(libs,"AEVRIX_POSTGRES_LIBRARY");
        void *lib=s->lib;LOAD(PGconn*,PQconnectdb,(const char*));LOAD(int,PQstatus,(const PGconn*));
        SQL_LOAD(pg_close,PQfinish);SQL_LOAD(pg_exec,PQexecParams);SQL_LOAD(pg_send,PQsendQueryParams);SQL_LOAD(pg_single,PQsetSingleRowMode);
        SQL_LOAD(pg_next,PQgetResult);SQL_LOAD(pg_status,PQresultStatus);SQL_LOAD(pg_fields,PQnfields);SQL_LOAD(pg_null,PQgetisnull);
        SQL_LOAD(pg_value,PQgetvalue);SQL_LOAD(pg_length,PQgetlength);SQL_LOAD(pg_count,PQcmdTuples);SQL_LOAD(pg_clear,PQclear);
        s->pg=PQconnectdb(conn);if(!s->pg||PQstatus(s->pg)!=0)av_fail("PostgreSQL connection failed");
    }else if(!strcmp(driver,"mysql")||!strcmp(driver,"mariadb")){
        const char *libs[]={"libmariadb.dll","libmysql.dll","libmariadb.so.3","libmysqlclient.so.24","libmysqlclient.so.21","libmysqlclient.so","libmariadb.dylib","libmysqlclient.dylib",NULL};s->lib=load_lib(libs,"AEVRIX_MYSQL_LIBRARY");
        void *lib=s->lib;LOAD(MYSQL*,mysql_init,(MYSQL*));LOAD(MYSQL*,mysql_real_connect,(MYSQL*,const char*,const char*,const char*,const char*,unsigned int,const char*,unsigned long));LOAD(int,mysql_set_character_set,(MYSQL*,const char*));
        SQL_LOAD(my_close,mysql_close);SQL_LOAD(my_query,mysql_real_query);SQL_LOAD(my_use,mysql_use_result);SQL_LOAD(my_fields,mysql_field_count);SQL_LOAD(my_row,mysql_fetch_row);SQL_LOAD(my_lengths,mysql_fetch_lengths);SQL_LOAD(my_free,mysql_free_result);SQL_LOAD(my_count,mysql_affected_rows);SQL_LOAD(my_error,mysql_errno);
        const char *host=av_env("AEVRIX_MYSQL_HOST"),*user=av_env("AEVRIX_MYSQL_USER"),*pw=av_env("AEVRIX_MYSQL_PASSWORD"),*port=av_env("AEVRIX_MYSQL_PORT");
        uint64_t n=*port?av_parse_u64(port):3306;if(n>65535||!*user)av_fail("MySQL user or port invalid");
        s->my=mysql_init(NULL);if(!s->my||!mysql_real_connect(s->my,*host?host:"127.0.0.1",user,pw,conn,(unsigned int)n,NULL,0))av_fail("MySQL/MariaDB connection failed");
        if(mysql_set_character_set(s->my,"utf8mb4"))av_fail("MySQL charset setup failed");
    }else av_fail("sql_open requires postgres, mysql or mariadb");
    return s;
}
static void sql_validate(av_sql_session s,const char *q,const char*const* p,int n){
    if(!s||s->busy)av_fail("SQL connection has an open cursor");
    if(n<0||n>4)av_fail("SQL parameter count exceeds four");
    if(strlen(q)>16777216)av_fail("SQL exceeds 16 MiB");
    for(int i=0;i<n;++i)if(strlen(p[i])>16777216)av_fail("SQL parameter exceeds 16 MiB");
}
static int my_command(av_sql_session s,const char *q){
    size_t n=strlen(q);if(n>ULONG_MAX)av_fail("SQL command too large");return s->my_query(s->my,q,(unsigned long)n);
}
static void my_prepare(av_sql_session s,const char *q,const char*const* p,int n){
    av_block *mark=av_scope_mark();
    if(my_command(s,hex_set("SET @av_sql = CONVERT(X'",q))||my_command(s,"PREPARE av_stmt FROM @av_sql"))av_fail("MySQL/MariaDB prepare failed");
    for(int i=0;i<n;i++){char prefix[64];snprintf(prefix,sizeof prefix,"SET @av_param%d = CONVERT(X'",i);
        if(my_command(s,hex_set(prefix,p[i])))av_fail("MySQL/MariaDB parameter setup failed");}
    static const char *const commands[]={"EXECUTE av_stmt","EXECUTE av_stmt USING @av_param0","EXECUTE av_stmt USING @av_param0, @av_param1",
        "EXECUTE av_stmt USING @av_param0, @av_param1, @av_param2","EXECUTE av_stmt USING @av_param0, @av_param1, @av_param2, @av_param3"};
    const char *cmd=commands[n];
    if(my_command(s,cmd))av_fail("MySQL/MariaDB execution failed");av_scope_cleanup(mark,NULL);
}
static uint64_t sql_execute(av_sql_session s,const char *q,const char*const* p,int n){
    sql_validate(s,q,p,n);
    if(s->pg){
        s->pending=s->pg_exec(s->pg,q,n,NULL,p,NULL,NULL,0);
        if(!s->pending||s->pg_status(s->pending)!=1)av_fail("PostgreSQL expected command result");
        char *count=s->pg_count(s->pending);uint64_t r=count&&*count?av_parse_u64(count):0;
        s->pg_clear(s->pending);s->pending=NULL;return r;
    }
    my_prepare(s,q,p,n);if(s->my_fields(s->my))av_fail("MySQL/MariaDB expected command result");
    unsigned long long count=s->my_count(s->my);if(count==ULLONG_MAX)av_fail("MySQL/MariaDB affected-row count unavailable");
    if(my_command(s,"DEALLOCATE PREPARE av_stmt"))av_fail("MySQL/MariaDB deallocate failed");return (uint64_t)count;
}
/* Fixed commands, not caller SQL, are sent directly on the same connection.
 * Client close rolls back uncommitted transactions; cursors retain sessions.
 * The state tracks helper calls, not arbitrary SQL or server implicit commits. */
static void sql_transaction(av_sql_session s,bool begin,bool rollback){
    sql_validate(s,"",NULL,0);
    if(begin?s->transaction:!s->transaction)av_fail(begin?"SQL transaction already active":"no active SQL transaction");
    const char *q=begin?(s->pg?"BEGIN":"START TRANSACTION"):(rollback?"ROLLBACK":"COMMIT");
    if(s->pg){
        s->pending=s->pg_exec(s->pg,q,0,NULL,NULL,NULL,NULL,0);
        if(!s->pending||s->pg_status(s->pending)!=1)av_fail("PostgreSQL transaction command failed");
        s->pg_clear(s->pending);s->pending=NULL;
    }else if(my_command(s,q)||s->my_fields(s->my))av_fail("MySQL/MariaDB transaction command failed");
    s->transaction=begin;
}
void av_sql_begin(av_sql_session s){sql_transaction(s,true,false);}
void av_sql_commit(av_sql_session s){sql_transaction(s,false,false);}
void av_sql_rollback(av_sql_session s){sql_transaction(s,false,true);}
static void sql_cursor_cleanup(void *raw){
    av_sql_rows r=raw;av_sql_session s=r->s;if(!s)return;
    if(r->pg){s->pg_clear(r->pg);r->pg=NULL;}
    if(r->my){s->my_free(r->my);r->my=NULL;}
    if(r->started&&!r->done&&!av_is_cleaning()){
        if(s->pg){PGresult *p;while((p=s->pg_next(s->pg)))s->pg_clear(p);}
        else if(my_command(s,"DEALLOCATE PREPARE av_stmt"))av_fail("MySQL/MariaDB deallocate failed");
    }
    s->busy=false;if(!av_is_cleaning())av_release_sql_session(s);
}
static av_sql_rows sql_query(av_sql_session s,const char *q,const char*const* p,int n){
    sql_validate(s,q,p,n);
    av_sql_rows r=av_alloc(sizeof *r);av_set_finalizer(r,sql_cursor_cleanup);r->s=av_retain_sql_session(s);s->busy=true;
    if(s->pg){
        if(!s->pg_send(s->pg,q,n,NULL,p,NULL,NULL,0))av_fail("PostgreSQL send query failed");
        r->started=true;if(!s->pg_single(s->pg))av_fail("PostgreSQL single-row mode unavailable");
    }else{my_prepare(s,q,p,n);r->started=true;r->fields=s->my_fields(s->my);r->my=s->my_use(s->my);if(!r->my||!r->fields)av_fail("MySQL/MariaDB expected row result");}
    return r;
}
bool av_sql_step(av_sql_rows r){
    if(r->done)return false;av_sql_session s=r->s;r->current=false;
    if(s->pg){
        if(r->pg)s->pg_clear(r->pg);r->pg=s->pg_next(s->pg);
        if(!r->pg)av_fail("PostgreSQL missing end of rows");
        int status=s->pg_status(r->pg);
        if(status==9){r->fields=(uint64_t)s->pg_fields(r->pg);return r->current=true;}
        if(status!=2)av_fail("PostgreSQL streaming query failed or result type mismatch");
        r->fields=(uint64_t)s->pg_fields(r->pg);s->pg_clear(r->pg);r->pg=NULL;
        PGresult *extra=s->pg_next(s->pg);if(extra){s->pg_clear(extra);av_fail("unexpected extra PostgreSQL result");}
    }else{
        r->row=s->my_row(r->my);if(r->row){r->lengths=s->my_lengths(r->my);if(!r->lengths)av_fail("MySQL/MariaDB row lengths unavailable");return r->current=true;}
        if(s->my_error(s->my))av_fail("MySQL/MariaDB row fetch failed");
        s->my_free(r->my);r->my=NULL;if(my_command(s,"DEALLOCATE PREPARE av_stmt"))av_fail("MySQL/MariaDB deallocate failed");
    }
    r->done=true;return false;
}
static void sql_column_check(av_sql_rows r,uint64_t i){if(!r->current||i>=r->fields||i>INT_MAX)av_fail("SQL row or column unavailable");}
uint64_t av_sql_columns(av_sql_rows r){return r->fields;}
bool av_sql_is_null(av_sql_rows r,uint64_t i){sql_column_check(r,i);return r->s->pg?r->s->pg_null(r->pg,0,(int)i)!=0:r->row[i]==NULL;}
const char *av_sql_text(av_sql_rows r,uint64_t i){
    if(av_sql_is_null(r,i))av_fail("SQL NULL cannot be represented as str");
    return r->s->pg?copy_text(r->s->pg_value(r->pg,0,(int)i),(size_t)r->s->pg_length(r->pg,0,(int)i)):copy_text(r->row[i],(size_t)r->lengths[i]);
}
static const char *sql_scalar(av_sql_session s,const char *q,const char*const* p,int n){
    av_sql_rows r=sql_query(s,q,p,n);if(!av_sql_step(r))av_fail("SQL scalar result is empty");const char *v=av_sql_text(r,0);av_release_sql_rows(r);return v;
}
uint64_t av_sql_exec0(av_sql_session s,const char *q){return sql_execute(s,q,NULL,0);}
uint64_t av_sql_exec(av_sql_session s,const char *q,const char *a){const char *v[]={a};return sql_execute(s,q,v,1);}
uint64_t av_sql_exec2(av_sql_session s,const char *q,const char *a,const char *b){const char *v[]={a,b};return sql_execute(s,q,v,2);}
uint64_t av_sql_exec3(av_sql_session s,const char *q,const char *a,const char *b,const char *c){const char *v[]={a,b,c};return sql_execute(s,q,v,3);}
uint64_t av_sql_exec4(av_sql_session s,const char *q,const char *a,const char *b,const char *c,const char *d){const char *v[]={a,b,c,d};return sql_execute(s,q,v,4);}
av_sql_rows av_sql_query0(av_sql_session s,const char *q){return sql_query(s,q,NULL,0);}
av_sql_rows av_sql_query(av_sql_session s,const char *q,const char *a){const char *v[]={a};return sql_query(s,q,v,1);}
av_sql_rows av_sql_query2(av_sql_session s,const char *q,const char *a,const char *b){const char *v[]={a,b};return sql_query(s,q,v,2);}
av_sql_rows av_sql_query3(av_sql_session s,const char *q,const char *a,const char *b,const char *c){const char *v[]={a,b,c};return sql_query(s,q,v,3);}
av_sql_rows av_sql_query4(av_sql_session s,const char *q,const char *a,const char *b,const char *c,const char *d){const char *v[]={a,b,c,d};return sql_query(s,q,v,4);}
const char *av_sql_scalar0(av_sql_session s,const char *q){return sql_scalar(s,q,NULL,0);}
const char *av_sql_scalar(av_sql_session s,const char *q,const char *a){const char *v[]={a};return sql_scalar(s,q,v,1);}
const char *av_sql_scalar2(av_sql_session s,const char *q,const char *a,const char *b){const char *v[]={a,b};return sql_scalar(s,q,v,2);}
const char *av_sql_scalar3(av_sql_session s,const char *q,const char *a,const char *b,const char *c){const char *v[]={a,b,c};return sql_scalar(s,q,v,3);}
const char *av_sql_scalar4(av_sql_session s,const char *q,const char *a,const char *b,const char *c,const char *d){const char *v[]={a,b,c,d};return sql_scalar(s,q,v,4);}
/* Optional ecosystem drivers use the explicit, locally installed bridge. */
static void frame(FILE *f,const char *s) {
    size_t n=strlen(s);
    if(n>16777216 || fprintf(f,"%zu\n",n)<0 || fwrite(s,1,n,f)!=n) av_fail("bridge input too large or write failed");
}
#ifdef _WIN32
static char *win_quote(const char *s) {
    size_t n=strlen(s);if(n>(SIZE_MAX-3)/2)av_fail("bridge path too long");
    char *v=av_alloc(n*2+3);char *o=v;*o++='"';
    while(*s){
        size_t slash=0;while(*s=='\\'){slash++;s++;}
        if(!*s||*s=='"'){for(size_t j=0;j<slash;j++)*o++='\\';}
        for(size_t j=0;j<slash;j++)*o++='\\';
        if(*s=='"')*o++='\\';
        if(*s)*o++=*s++;
    }
    *o++='"';*o=0;return v;
}
static HANDLE inherited(HANDLE h) {
    HANDLE result=NULL;
    if(h==INVALID_HANDLE_VALUE||!DuplicateHandle(GetCurrentProcess(),h,GetCurrentProcess(),&result,0,TRUE,DUPLICATE_SAME_ACCESS)) av_fail("bridge handle unavailable");
    return result;
}
static bool run_win_bridge(const char *python,const char *helper,FILE *input,FILE *output,uint64_t timeout) {
    HANDLE in=inherited((HANDLE)_get_osfhandle(_fileno(input)));
    HANDLE out=inherited((HANDLE)_get_osfhandle(_fileno(output)));
    HANDLE err=inherited(GetStdHandle(STD_ERROR_HANDLE));
    STARTUPINFOA si={0};PROCESS_INFORMATION pi={0};si.cb=sizeof si;
    si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=in;si.hStdOutput=out;si.hStdError=err;
    char *cmd=av_copy(av_concat(av_concat(win_quote(python)," "),win_quote(helper)));
    BOOL ok=CreateProcessA(NULL,cmd,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,NULL,&si,&pi);
    CloseHandle(in);CloseHandle(out);CloseHandle(err);
    if(!ok)return false;
    DWORD status=1;
    DWORD wait=WaitForSingleObject(pi.hProcess,(DWORD)timeout);
    if(wait==WAIT_TIMEOUT){TerminateProcess(pi.hProcess,124);WaitForSingleObject(pi.hProcess,INFINITE);}
    bool success=wait==WAIT_OBJECT_0&&GetExitCodeProcess(pi.hProcess,&status)&&status==0;
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return success;
}
#endif
static FILE *private_temp(void) {
#ifdef _WIN32
    char path[MAX_PATH],name[MAX_PATH];DWORD n=GetTempPathA(MAX_PATH,path);
    if(!n||n>=MAX_PATH||!GetTempFileNameA(path,"avx",0,name)) return NULL;
    int fd=_open(name,_O_BINARY|_O_RDWR|_O_TRUNC|_O_TEMPORARY,_S_IREAD|_S_IWRITE);
    if(fd<0){DeleteFileA(name);return NULL;}
    FILE *f=_fdopen(fd,"w+b");if(!f)_close(fd);return f;
#else
    return tmpfile();
#endif
}
static const char *bridge(const char *driver,const char *conn,const char *q,const char *p,const char *kind) {
    const char *helper=av_env("AEVRIX_DB_BRIDGE");
    if(!*helper || !absolute_path(helper)) av_fail("set AEVRIX_DB_BRIDGE to the absolute path of db_bridge.py");
    const char *python=av_env("AEVRIX_PYTHON"); if(!*python) {
#ifdef _WIN32
        python="python.exe";
#else
        python="python3";
#endif
    }
    const char *deadline=av_env("AEVRIX_DB_TIMEOUT_MS");uint64_t timeout=*deadline?av_parse_u64(deadline):30000;
    if(!timeout||timeout>300000)av_fail("invalid database bridge timeout");
    FILE *input=private_temp(),*output=private_temp();
    if(!input||!output) av_fail("cannot create private bridge streams");
    frame(input,driver);frame(input,conn);frame(input,q);frame(input,p?p:"");frame(input,p?"1":"0");frame(input,kind);
    if(fflush(input)||fseek(input,0,SEEK_SET)) av_fail("bridge input unavailable");
#ifdef _WIN32
    bool success=run_win_bridge(python,helper,input,output,timeout);
#else
    pid_t pid=fork();
    if(pid<0) av_fail("cannot start database bridge");
    if(pid==0){
        if(dup2(fileno(input),STDIN_FILENO)<0||dup2(fileno(output),STDOUT_FILENO)<0) _exit(126);
        fclose(input);fclose(output);
        execlp(python,python,helper,(char*)NULL); _exit(127);
    }
    int status=0;pid_t w=0;struct timespec start,now;
    if(clock_gettime(CLOCK_MONOTONIC,&start)!=0){kill(pid,SIGKILL);waitpid(pid,&status,0);av_fail("bridge timer unavailable");}
    bool expired=false;
    for(;;){
        w=waitpid(pid,&status,WNOHANG);
        if(w==pid||(w<0&&errno!=EINTR))break;
        if(clock_gettime(CLOCK_MONOTONIC,&now)!=0){expired=true;break;}
        int64_t elapsed=(int64_t)(now.tv_sec-start.tv_sec)*1000+(now.tv_nsec-start.tv_nsec)/1000000;
        if(elapsed>=(int64_t)timeout){expired=true;break;}
        struct timespec delay={0,10000000};nanosleep(&delay,NULL);
    }
    if(expired){kill(pid,SIGKILL);do{w=waitpid(pid,&status,0);}while(w<0&&errno==EINTR);}
    bool success=!expired&&w==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0;
#endif
    fclose(input);
    if(!success) {fclose(output); av_fail("database bridge failed; check driver, connection, query and configuration");}
    if(fseek(output,0,SEEK_END)) av_fail("bridge response seek failed");
    long n=ftell(output);
    if(n<3||n>16777220||fseek(output,0,SEEK_SET)) av_fail("invalid bridge response size");
    char *result=av_alloc((size_t)n+1);
    if(fread(result,1,(size_t)n,output)!=(size_t)n) av_fail("bridge response read failed");
    fclose(output);
    size_t header=0;
    if(!memcmp(result,"OK\n",3)) header=3;
    else if(n>=4&&!memcmp(result,"OK\r\n",4)) header=4;
    else av_fail("invalid bridge response");
    size_t payload=(size_t)n-header;
    if(payload>16777216||memchr(result+header,0,payload)) av_fail("invalid bridge response");
    memmove(result,result+header,payload);
    result[payload]=0;
    return result;
}
static db_result db_run(const char *driver,const char *conn,const char *q,const char *p,bool scalar) {
    if(strlen(q)>16777216||(p&&strlen(p)>16777216)) av_fail("SQL exceeds 16 MiB");
    if(!strcmp(driver,"sqlite")) return sqlite_run(conn,q,p,scalar);
    if(!strcmp(driver,"postgres")||!strcmp(driver,"postgresql")) return postgres_run(conn,q,p,scalar);
    if(!strcmp(driver,"mysql")||!strcmp(driver,"mariadb")) return mysql_run(conn,q,p,scalar);
    if(!strcmp(driver,"sqlserver")||!strcmp(driver,"odbc")||!strcmp(driver,"oracle")||!strcmp(driver,"clickhouse")) {
        const char *v=bridge(driver,conn,q,p,scalar?"scalar":"exec");
        return scalar?(db_result){0,v}:(db_result){av_parse_u64(v),NULL};
    }
    av_fail("unsupported database driver");
}
/* Retain only the returned result allocation; all raw native-client and
 * helper scratch buffers are bounded to one call. */
static db_result scoped_run(const char *d,const char *c,const char *q,const char *p,bool scalar) {
    av_block *mark=av_scope_mark();db_result r=db_run(d,c,q,p,scalar);
    av_scope_cleanup(mark,r.text);return r;
}
uint64_t av_db_exec(const char *d,const char *c,const char *q,const char *p) {return scoped_run(d,c,q,p,false).count;}
const char *av_db_scalar(const char *d,const char *c,const char *q,const char *p) {return scoped_run(d,c,q,p,true).text;}
uint64_t av_db_exec0(const char *d,const char *c,const char *q) {return scoped_run(d,c,q,NULL,false).count;}
const char *av_db_scalar0(const char *d,const char *c,const char *q) {return scoped_run(d,c,q,NULL,true).text;}
const char *av_db_command(const char *d,const char *c,const char *q) {
    if(strcmp(d,"mongodb")&&strcmp(d,"redis")) av_fail("db_command requires mongodb or redis");
    av_block *mark=av_scope_mark();const char *result=bridge(d,c,q,NULL,"command");
    av_scope_cleanup(mark,result);return result;
}
)AEVRIX_SRC";
inline constexpr const char* av_std_c = R"AEVRIX_SRC(#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE 1
#endif
#define _POSIX_C_SOURCE 200809L
#include "av_runtime.h"
#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <sys/stat.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
#include <io.h>
#define AV_STAT struct _stat64
#define AV_STAT_FN _stat64
#define AV_REG(m) (((m)&_S_IFMT)==_S_IFREG)
#define AV_DIR(m) (((m)&_S_IFMT)==_S_IFDIR)
#else
#include <unistd.h>
#define AV_STAT struct stat
#define AV_STAT_FN stat
#define AV_REG(m) S_ISREG(m)
#define AV_DIR(m) S_ISDIR(m)
#endif
/* All returned text is managed, including zero-length results. */
static char *text_n(const char *s,size_t n){if(n==SIZE_MAX)av_fail("string too large");char *r=av_text_overwrite(n);memcpy(r,s,n);return r;}
static bool space_ascii(unsigned char c){return c==' '||c=='\t'||c=='\r'||c=='\n'||c=='\v'||c=='\f';}
bool av_str_contains(const char *s,const char *q){return strstr(s,q)!=NULL;}
bool av_str_starts(const char *s,const char *q){return strncmp(s,q,strlen(q))==0;}
bool av_str_ends(const char *s,const char *q){size_t n=strlen(s),m=strlen(q);return m<=n&&!memcmp(s+n-m,q,m);}
uint64_t av_str_find(const char *s,const char *q){const char *p=strstr(s,q);return p?(uint64_t)(p-s):UINT64_MAX;}
const char *av_str_slice(const char *s,uint64_t p,uint64_t n){size_t len=strlen(s);if(p>len||n>len-p)av_fail("string slice out of bounds");return text_n(s+(size_t)p,(size_t)n);}
const char *av_str_lower(const char *s){char *r=av_copy(s);for(char *p=r;*p;p++)if(*p>='A'&&*p<='Z')*p=(char)(*p+'a'-'A');return r;}
const char *av_str_upper(const char *s){char *r=av_copy(s);for(char *p=r;*p;p++)if(*p>='a'&&*p<='z')*p=(char)(*p+'A'-'a');return r;}
const char *av_str_trim(const char *s){size_t n=strlen(s);while(n&&space_ascii((unsigned char)*s)){s++;n--;}while(n&&space_ascii((unsigned char)s[n-1]))n--;return text_n(s,n);}
const char *av_str_repeat(const char *s,uint64_t count){
    size_t n=strlen(s);if(!n||!count)return av_copy("");
    if(count>(SIZE_MAX-1)/n)av_fail("string repeat overflow");
    size_t len=n*(size_t)count;char *r=av_text_overwrite(len);
    if(n==1){memset(r,(unsigned char)*s,len);return r;}
    memcpy(r,s,n);
    // Duplicate the initialized prefix with non-overlapping copies. The
    // total bytes written are unchanged, but copy-call count is logarithmic.
    for(size_t filled=n;filled<len;){
        size_t step=len-filled;if(step>filled)step=filled;
        memcpy(r+filled,r,step);filled+=step;
    }
    return r;
}
const char *av_str_replace(const char *s,const char *q,const char *with){
    size_t n=strlen(s),a=strlen(q),b=strlen(with),count=0;if(!a)av_fail("empty replacement pattern");const char *p=s,*x;
    /* Equal-length single-byte replacement needs neither a count pass
     * nor repeated substring searches. The output size is known. */
    if(a==1&&b==1){
        char *r=av_text_overwrite(n);
        unsigned char from=(unsigned char)*q,to=(unsigned char)*with;
        for(size_t i=0;i<n;++i){unsigned char v=(unsigned char)s[i];r[i]=(char)(v==from?to:v);}
        return r;
    }
    while((x=strstr(p,q))){count++;p=x+a;}
    if(b>a&&count>(SIZE_MAX-n-1)/(b-a))av_fail("replacement too large");
    size_t len=b>=a?n+count*(b-a):n-count*(a-b);char *r=av_text_overwrite(len),*dst=r;p=s;
    while((x=strstr(p,q))){size_t k=(size_t)(x-p);memcpy(dst,p,k);dst+=k;memcpy(dst,with,b);dst+=b;p=x+a;}memcpy(dst,p,strlen(p));return r;
}
int64_t av_parse_i64(const char *s){bool neg=*s=='-';if(neg||*s=='+')s++;if(!*s)av_fail("invalid i64");uint64_t n=av_parse_u64(s),lim=neg?UINT64_C(9223372036854775808):INT64_MAX;if(n>lim)av_fail("signed conversion overflow");if(neg&&n==lim)return INT64_MIN;return neg?-(int64_t)n:(int64_t)n;}
const char *av_i64_str(int64_t v){char b[32];snprintf(b,sizeof b,"%" PRId64,v);return av_copy(b);}
bool av_finite(double n){uint64_t bits;memcpy(&bits,&n,sizeof bits);return (bits&UINT64_C(0x7ff0000000000000))!=UINT64_C(0x7ff0000000000000);}
double av_parse_f64(const char *s){if(!*s||space_ascii((unsigned char)*s))av_fail("invalid f64");for(const char *p=s;*p;p++)if(!strchr("0123456789.+-eE",*p))av_fail("invalid f64");char *end=NULL;errno=0;double n=strtod(s,&end);if(end==s||*end||errno==ERANGE||!av_finite(n))av_fail("invalid or out-of-range f64");return n;}
const char *av_f64_str(double n){char b[64];if(!av_finite(n))av_fail("nonfinite f64 cannot be formatted");snprintf(b,sizeof b,"%.17g",n);return av_copy(b);}
double av_u64_f64(uint64_t n){return (double)n;}
double av_i64_f64(int64_t n){return (double)n;}
uint64_t av_f64_u64(double x){if(!av_finite(x)||x<0.0||x>=0x1p64)av_fail("f64 to u64 conversion overflow");return (uint64_t)x;}
int64_t av_f64_i64(double x){if(!av_finite(x)||x< -0x1p63||x>=0x1p63)av_fail("f64 to i64 conversion overflow");return (int64_t)x;}
double av_math_sqrt(double x){return sqrt(x);} double av_math_pow(double x,double y){return pow(x,y);}
double av_math_log(double x){return log(x);} double av_math_exp(double x){return exp(x);}
double av_math_sin(double x){return sin(x);} double av_math_cos(double x){return cos(x);} double av_math_tan(double x){return tan(x);}
double av_math_atan2(double y,double x){return atan2(y,x);} double av_math_floor(double x){return floor(x);} double av_math_ceil(double x){return ceil(x);}
double av_math_round(double x){return round(x);} double av_math_abs(double x){return fabs(x);} double av_math_pi(void){return 0x1.921fb54442d18p+1;}
uint64_t av_bit_count(uint64_t n){return (uint64_t)__builtin_popcountll(n);}
uint64_t av_bit_clz(uint64_t n){return n?(uint64_t)__builtin_clzll(n):64;}
uint64_t av_bit_ctz(uint64_t n){return n?(uint64_t)__builtin_ctzll(n):64;}
void av_fill_u64(av_u64s a,uint64_t x){for(size_t i=0;i<a.len;i++)a.data[i]=x;}void av_fill_f64(av_f64s a,double x){for(size_t i=0;i<a.len;i++)a.data[i]=x;}
av_u64s av_slice_u64(av_u64s a,uint64_t p,uint64_t n){if(p>a.len||n>a.len-p)av_fail("array slice out of bounds");av_u64s r=av_array_u64_overwrite(n);memcpy(r.data,a.data+(size_t)p,r.len*sizeof *r.data);return r;}
av_f64s av_slice_f64(av_f64s a,uint64_t p,uint64_t n){if(p>a.len||n>a.len-p)av_fail("array slice out of bounds");av_f64s r=av_array_f64_overwrite(n);memcpy(r.data,a.data+(size_t)p,r.len*sizeof *r.data);return r;}
av_u64s av_clone_u64(av_u64s a){return av_slice_u64(a,0,a.len);}av_f64s av_clone_f64(av_f64s a){return av_slice_f64(a,0,a.len);}
/* Type-specialized introsort: bounded recursion, heapsort fallback, and
 * small-span insertion sort. Unlike qsort, comparisons inline. */
#define AV_DEFINE_SORT(TYPE,SUFFIX) \
static inline void av_swap_##SUFFIX(TYPE *a,TYPE *b){TYPE t=*a;*a=*b;*b=t;} \
static void av_sift_##SUFFIX(TYPE *a,size_t root,size_t n){ \
    TYPE value=a[root]; \
    while(root<n/2){size_t child=root*2+1; \
        if(child+1<n&&a[child]<a[child+1])++child; \
        if(value>=a[child])break; \
        a[root]=a[child];root=child; \
    }a[root]=value; \
} \
static void av_heap_##SUFFIX(TYPE *a,size_t n){ \
    for(size_t i=n/2;i>0;--i)av_sift_##SUFFIX(a,i-1,n); \
    for(size_t i=n;i>1;--i){av_swap_##SUFFIX(a,a+i-1);av_sift_##SUFFIX(a,0,i-1);} \
} \
static void av_intro_##SUFFIX(TYPE *a,size_t n,unsigned depth){ \
    while(n>24){ \
        if(!depth){av_heap_##SUFFIX(a,n);return;}--depth; \
        TYPE x=a[0],y=a[n/2],z=a[n-1]; \
        TYPE pivot=x<y?(y<z?y:(x<z?z:x)):(x<z?x:(y<z?z:y)); \
        /* Hoare partition; the median is a sentinel value inside this span. */ \
        size_t i=0,j=n-1; \
        for(;;){ \
            while(a[i]<pivot)++i; \
            while(a[j]>pivot)--j; \
            if(i>=j)break; \
            av_swap_##SUFFIX(a+i,a+j);++i;--j; \
        } \
        size_t left=j+1; \
        if(left==n){av_heap_##SUFFIX(a,n);return;} \
        /* Recurse on the smaller side; tail-iterate the other. */ \
        if(left<n-left){av_intro_##SUFFIX(a,left,depth);a+=left;n-=left;} \
        else{av_intro_##SUFFIX(a+left,n-left,depth);n=left;} \
    } \
    for(size_t i=1;i<n;++i){TYPE v=a[i];size_t j=i; \
        while(j&&a[j-1]>v){a[j]=a[j-1];--j;}a[j]=v; \
    } \
} \
    /* end */
AV_DEFINE_SORT(uint64_t,u64)
AV_DEFINE_SORT(double,f64)
#undef AV_DEFINE_SORT
static unsigned av_sort_depth(size_t n){unsigned depth=0;for(;n>1;n>>=1)depth+=2;return depth;}
/* MSD radix partitioning with cycle-leader permutation: no heap buffer,
 * no extra managed allocation, at most eight byte levels. Below the
 * crossover, typed introsort is faster than initializing 256 buckets.
 * Skip common high bytes and detect monotonic spans before partitioning. */
#define AV_RADIX_CUTOFF 1024u
static void av_radix_u64(uint64_t *a,size_t n){
    if(n<AV_RADIX_CUTOFF){av_intro_u64(a,n,av_sort_depth(n));return;}
    uint64_t first=a[0],prev=first,diff=0;
    bool ascending=true,descending=true;
    for(size_t i=1;i<n;++i){
        uint64_t v=a[i];diff|=v^first;
        ascending&=prev<=v;descending&=prev>=v;prev=v;
    }
    if(ascending)return;
    if(descending){for(size_t i=0;i<n/2;++i)av_swap_u64(a+i,a+n-1-i);return;}
    /* Nonascending implies a nonzero difference. */
    unsigned shift=(63u-(unsigned)__builtin_clzll(diff))&~7u;
    size_t count[256]={0},next[256],end[256];
    for(size_t i=0;i<n;++i)++count[(a[i]>>shift)&255u];
    /* If all differing bits are in this byte, reconstruct the exact
     * keys directly from the histogram. No random cycle swaps or
     * further recursive sorting are needed, even for a nonzero prefix. */
    uint64_t byte_mask=UINT64_C(255)<<shift;
    if((diff&~byte_mask)==0){
        uint64_t common=first&~byte_mask;
        size_t pos=0;
        for(unsigned b=0;b<256;++b){
            uint64_t value=common|((uint64_t)b<<shift);
            for(size_t j=0;j<count[b];++j)a[pos++]=value;
        }
        return;
    }
    size_t offset=0;
    for(unsigned b=0;b<256;++b){next[b]=offset;offset+=count[b];end[b]=offset;}
    for(unsigned b=0;b<256;++b){
        while(next[b]<end[b]){
            uint64_t v=a[next[b]];unsigned dst=(unsigned)((v>>shift)&255u);
            if(dst==b){++next[b];continue;}
            /* Each misplaced key occupies the next unfilled slot in its
             * own bucket. Its bucket cannot be full while this key lies
             * outside it, by the original histogram. */
            size_t j=next[dst]++;
            a[next[b]]=a[j];a[j]=v;
        }
    }
    if(!shift)return;
    for(unsigned b=0;b<256;++b)if(count[b]>1)av_radix_u64(a+end[b]-count[b],count[b]);
}
#undef AV_RADIX_CUTOFF
void av_sort_u64(av_u64s a){av_radix_u64(a.data,a.len);}
void av_sort_f64(av_f64s a){for(size_t i=0;i<a.len;i++)if(!av_finite(a.data[i]))av_fail("sort requires finite values");av_intro_f64(a.data,a.len,av_sort_depth(a.len));}
uint64_t av_sum_u64(av_u64s a){uint64_t n=0;for(size_t i=0;i<a.len;i++)n+=a.data[i];return n;}
double av_sum_f64(av_f64s a){double n=0;for(size_t i=0;i<a.len;i++)n+=a.data[i];return n;}
uint64_t av_lower_bound_u64(av_u64s a,uint64_t x){size_t lo=0,hi=a.len;while(lo<hi){size_t m=lo+(hi-lo)/2;if(a.data[m]<x)lo=m+1;else hi=m;}return lo;}
uint64_t av_upper_bound_u64(av_u64s a,uint64_t x){size_t lo=0,hi=a.len;while(lo<hi){size_t m=lo+(hi-lo)/2;if(a.data[m]<=x)lo=m+1;else hi=m;}return lo;}
uint64_t av_search_u64(av_u64s a,uint64_t x){uint64_t i=av_lower_bound_u64(a,x);return i<a.len&&a.data[i]==x?i:UINT64_MAX;}
double av_dot_f64(av_f64s a,av_f64s b){if(a.len!=b.len)av_fail("array length mismatch");double sum=0;for(size_t i=0;i<a.len;i++)sum+=a.data[i]*b.data[i];return sum;}
static int path_stat(const char *p,AV_STAT *st){if(!AV_STAT_FN(p,st))return 1;if(errno==ENOENT||errno==ENOTDIR)return 0;av_fail("filesystem stat failed");}
bool av_file_exists(const char *p){AV_STAT st;return path_stat(p,&st)&&AV_REG(st.st_mode);}
bool av_dir_exists(const char *p){AV_STAT st;return path_stat(p,&st)&&AV_DIR(st.st_mode);}
uint64_t av_file_size(const char *p){AV_STAT st;if(!path_stat(p,&st)||!AV_REG(st.st_mode)||st.st_size<0)av_fail("not a regular file");return (uint64_t)st.st_size;}
void av_file_append(const char *p,const char *s){FILE *f=fopen(p,"ab");if(!f)av_fail("cannot append file");size_t n=strlen(s),w=fwrite(s,1,n,f);int rc=fclose(f);if(w!=n||rc)av_fail("file append failed");}
bool av_dir_create(const char *p){
#ifdef _WIN32
    int rc=_mkdir(p);
#else
    int rc=mkdir(p,0777);
#endif
    if(!rc)return true;if(errno==EEXIST&&av_dir_exists(p))return false;av_fail("directory creation failed");
}
bool av_file_remove(const char *p){
#ifdef _WIN32
    int rc=_unlink(p);
#else
    int rc=unlink(p);
#endif
    if(!rc)return true;if(errno==ENOENT)return false;av_fail("file removal failed");
}
const char *av_path_join(const char *a,const char *b){if(!*a)return av_copy(b);if(!*b)return av_copy(a);if(*b=='/'||*b=='\\'||(b[1]==':'))av_fail("second path must be relative");size_t n=strlen(a),m=strlen(b);bool sep=a[n-1]!='/'&&a[n-1]!='\\';if(m>SIZE_MAX-n-2)av_fail("path too large");char *s=av_alloc(n+m+sep+1);memcpy(s,a,n);if(sep)s[n++]='/';memcpy(s+n,b,m);return s;}
const char *av_cwd(void){size_t n=256;while(n<=1048576){char *b=av_alloc(n);
#ifdef _WIN32
    if(_getcwd(b,(int)n))return b;
#else
    if(getcwd(b,n))return b;
#endif
    int e=errno;av_drop(av_owner(b));if(e!=ERANGE)av_fail("getcwd failed");n*=2;}av_fail("working directory too long");}
uint64_t av_unix_ms(void){
#ifdef _WIN32
    FILETIME t;GetSystemTimeAsFileTime(&t);ULARGE_INTEGER n;n.LowPart=t.dwLowDateTime;n.HighPart=t.dwHighDateTime;if(n.QuadPart<UINT64_C(116444736000000000))av_fail("clock before epoch");return (n.QuadPart-UINT64_C(116444736000000000))/10000;
#else
    struct timespec t;if(clock_gettime(CLOCK_REALTIME,&t)||t.tv_sec<0||(uint64_t)t.tv_sec>UINT64_MAX/1000)av_fail("wall clock failed");return (uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000;
#endif
}
uint64_t av_monotonic_ns(void){
#ifdef _WIN32
    LARGE_INTEGER n,f;if(!QueryPerformanceCounter(&n)||!QueryPerformanceFrequency(&f)||f.QuadPart<=0||n.QuadPart<0)av_fail("monotonic clock failed");uint64_t a=(uint64_t)n.QuadPart,b=(uint64_t)f.QuadPart;if(a/b>UINT64_MAX/1000000000)av_fail("clock overflow");return a/b*1000000000+(uint64_t)((long double)(a%b)*1000000000.0L/(long double)b);
#else
    struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t)||t.tv_sec<0||(uint64_t)t.tv_sec>UINT64_MAX/1000000000)av_fail("monotonic clock failed");return (uint64_t)t.tv_sec*1000000000+(uint64_t)t.tv_nsec;
#endif
}
void av_sleep_ms(uint64_t ms){if(ms>86400000)av_fail("sleep exceeds one day");
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    struct timespec t={(time_t)(ms/1000),(long)(ms%1000)*1000000};while(nanosleep(&t,&t)){if(errno!=EINTR)av_fail("sleep failed");}
#endif
}
const char *av_os_name(void){
#ifdef _WIN32
    return av_copy("windows");
#elif defined(__APPLE__)
    return av_copy("macos");
#elif defined(__linux__)
    return av_copy("linux");
#else
    return av_copy("unix");
#endif
}
const char *av_arch_name(void){
#if defined(__aarch64__) || defined(_M_ARM64)
    return av_copy("arm64");
#elif defined(__x86_64__) || defined(_M_X64)
    return av_copy("x86_64");
#else
    return av_copy("other");
#endif
}
uint64_t av_cpu_count(void){
#ifdef _WIN32
    SYSTEM_INFO s;GetSystemInfo(&s);return s.dwNumberOfProcessors?s.dwNumberOfProcessors:1;
#else
    long n=sysconf(_SC_NPROCESSORS_ONLN);return n>0?(uint64_t)n:1;
#endif
}
)AEVRIX_SRC";
inline constexpr const char* av_json_c = R"AEVRIX_SRC(#include "av_runtime.h"
#include <stdlib.h>
#include <stdio.h>
#include <limits.h>
#define JSON_MAX (16u*1024u*1024u)
typedef struct {const char *p,*end;} jp;
typedef struct {const char *a,*b;char kind;} jvalue;
static void ws(jp *p){while(p->p<p->end&&strchr(" \n\r\t",*p->p))p->p++;}
static bool take(jp *p,char c){if(p->p<p->end&&*p->p==c){p->p++;return true;}return false;}
static bool digitj(char c){return c>='0'&&c<='9';}
static bool uhex(jp *p,unsigned *v){*v=0;for(int i=0;i<4;i++){if(p->p==p->end)return false;char c=*p->p++;int x=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;if(x<0)return false;*v=(*v<<4)|(unsigned)x;}return true;}
static bool utf8char(jp *p){unsigned c=(unsigned char)*p->p++;if(c<128)return true;unsigned n,v,min;if(c>=0xc2&&c<=0xdf){n=1;v=c&31;min=128;}else if(c>=0xe0&&c<=0xef){n=2;v=c&15;min=2048;}else if(c>=0xf0&&c<=0xf4){n=3;v=c&7;min=65536;}else return false;
    if((size_t)(p->end-p->p)<n)return false;while(n--){unsigned b=(unsigned char)*p->p++;if((b&0xc0)!=0x80)return false;v=(v<<6)|(b&63);}return v>=min&&v<=0x10ffff&&!(v>=0xd800&&v<=0xdfff);}
static bool stringj(jp *p){if(!take(p,'"'))return false;while(p->p<p->end){unsigned c=(unsigned char)*p->p;if(c=='"'){p->p++;return true;}if(c<32)return false;
    if(c!='\\'){if(!utf8char(p))return false;continue;}p->p++;if(p->p==p->end)return false;char e=*p->p++;if(e=='u'){unsigned x,y;if(!uhex(p,&x))return false;if(x>=0xd800&&x<=0xdbff){if(!take(p,'\\')||!take(p,'u')||!uhex(p,&y)||y<0xdc00||y>0xdfff)return false;}else if(x>=0xdc00&&x<=0xdfff)return false;}else if(!strchr("\"\\/bfnrt",e))return false;}return false;}
static bool numberj(jp *p){take(p,'-');if(p->p==p->end)return false;if(take(p,'0')){}else{if(*p->p<'1'||*p->p>'9')return false;while(p->p<p->end&&digitj(*p->p))p->p++;}
    if(take(p,'.')){if(p->p==p->end||!digitj(*p->p))return false;while(p->p<p->end&&digitj(*p->p))p->p++;}
    if(take(p,'e')||take(p,'E')){if(!take(p,'+'))take(p,'-');if(p->p==p->end||!digitj(*p->p))return false;while(p->p<p->end&&digitj(*p->p))p->p++;}return true;}
static bool match(jp *p,const char *s){size_t n=strlen(s);if((size_t)(p->end-p->p)<n||memcmp(p->p,s,n))return false;p->p+=n;return true;}
static bool valuej(jp *p,unsigned depth,jvalue *out){if(depth>64)return false;ws(p);if(p->p==p->end)return false;const char *a=p->p;char c=*p->p;
    if(c=='"'){if(!stringj(p))return false;}
    else if(c=='{'||c=='['){p->p++;ws(p);char close=c=='{'?'}':']';if(!take(p,close)){while(true){if(c=='{'){if(!stringj(p))return false;ws(p);if(!take(p,':'))return false;}if(!valuej(p,depth+1,NULL))return false;ws(p);if(take(p,close))break;if(!take(p,','))return false;ws(p);}}}
    else if(c=='t'){if(!match(p,"true"))return false;}else if(c=='f'){if(!match(p,"false"))return false;}else if(c=='n'){if(!match(p,"null"))return false;}else{if(!numberj(p))return false;c='0';}
    if(out)*out=(jvalue){a,p->p,c};return true;
}
static bool rootj(const char *s,jvalue *v){size_t n=strlen(s);if(n>JSON_MAX)return false;jp p={s,s+n};if(!valuej(&p,0,v))return false;ws(&p);return p.p==p.end;}
bool av_json_valid(const char *s){return rootj(s,NULL);}
static jvalue root(const char *s){jvalue v;if(!rootj(s,&v))av_fail("invalid or oversized JSON");return v;}
static char *raw(jvalue v){size_t n=(size_t)(v.b-v.a);char *s=av_alloc(n+1);memcpy(s,v.a,n);return s;}
static char *emit_utf8(char *o,unsigned x){if(!x)av_fail("JSON string contains NUL");if(x<128)*o++=(char)x;else if(x<2048){*o++=(char)(0xc0|(x>>6));*o++=(char)(0x80|(x&63));}else if(x<65536){*o++=(char)(0xe0|(x>>12));*o++=(char)(0x80|((x>>6)&63));*o++=(char)(0x80|(x&63));}else{*o++=(char)(0xf0|(x>>18));*o++=(char)(0x80|((x>>12)&63));*o++=(char)(0x80|((x>>6)&63));*o++=(char)(0x80|(x&63));}return o;}
static char *decode_j(jvalue v){if(v.kind!='"')av_fail("JSON value is not a string");char *r=av_alloc((size_t)(v.b-v.a)),*o=r;jp p={v.a+1,v.b-1};
    while(p.p<p.end){char c=*p.p++;if(c!='\\'){*o++=c;continue;}c=*p.p++;switch(c){case 'b':*o++='\b';break;case 'f':*o++='\f';break;case 'n':*o++='\n';break;case 'r':*o++='\r';break;case 't':*o++='\t';break;case 'u':{unsigned x=0,y=0;if(!uhex(&p,&x))av_fail("invalid Unicode escape");if(x>=0xd800&&x<=0xdbff){p.p+=2;if(!uhex(&p,&y))av_fail("invalid Unicode escape");x=0x10000+((x-0xd800)<<10)+(y-0xdc00);}o=emit_utf8(o,x);break;}default:*o++=c;}}return r;}
const char *av_json_string(const char *s){return decode_j(root(s));}
const char *av_json_quote(const char *s){size_t n=strlen(s),len=2;if(n>JSON_MAX)av_fail("JSON input exceeds limit");jp p={s,s+n};
    while(p.p<p.end){unsigned c=(unsigned char)*p.p;const char *start=p.p;if(!utf8char(&p))av_fail("invalid UTF-8 for JSON");len+=c<32?6:c=='"'||c=='\\'?2:(size_t)(p.p-start);if(len>JSON_MAX)av_fail("JSON output exceeds limit");}
    char *r=av_alloc(len+1),*o=r;*o++='"';const char hex[]="0123456789abcdef";for(size_t i=0;i<n;i++){unsigned c=(unsigned char)s[i];if(c<32){*o++='\\';*o++='u';*o++='0';*o++='0';*o++=hex[c>>4];*o++=hex[c&15];}else{if(c=='"'||c=='\\')*o++='\\';*o++=(char)c;}}*o++='"';return r;
}
const char *av_json_kind(const char *s){char k=root(s).kind;return av_copy(k=='{'?"object":k=='['?"array":k=='"'?"string":k=='0'?"number":k=='n'?"null":"bool");}
static bool object_find(jvalue v,const char *key,jvalue *out){if(v.kind!='{')av_fail("JSON value is not an object");jp p={v.a+1,v.b-1};ws(&p);while(p.p<p.end){jvalue k,x;if(!valuej(&p,0,&k)||k.kind!='"')av_fail("invalid JSON key");ws(&p);if(!take(&p,':')||!valuej(&p,0,&x))av_fail("invalid JSON member");char *name=decode_j(k);bool equal=!strcmp(name,key);av_drop(av_owner(name));if(equal){if(out)*out=x;return true;}ws(&p);if(!take(&p,','))break;ws(&p);}return false;}
bool av_json_has(const char *s,const char *key){return object_find(root(s),key,NULL);}
const char *av_json_get(const char *s,const char *key){jvalue v;if(!object_find(root(s),key,&v))av_fail("JSON field not found");return raw(v);}
static uint64_t array_scan(jvalue v,uint64_t idx,jvalue *out){if(v.kind!='[')av_fail("JSON value is not an array");jp p={v.a+1,v.b-1};ws(&p);uint64_t n=0;while(p.p<p.end){jvalue x;if(!valuej(&p,0,&x))av_fail("invalid JSON item");if(out&&idx==n){*out=x;return n+1;}n++;ws(&p);if(!take(&p,','))break;ws(&p);}return n;}
const char *av_json_index(const char *s,uint64_t i){jvalue v;uint64_t n=array_scan(root(s),i,&v);if(n<=i)av_fail("JSON index out of bounds");return raw(v);}
uint64_t av_json_length(const char *s){return array_scan(root(s),0,NULL);}
av_f64s av_json_f64_array(const char *s){jvalue v=root(s);uint64_t n=array_scan(v,0,NULL);av_f64s a=av_array_f64(n);jp p={v.a+1,v.b-1};for(size_t i=0;i<a.len;i++){jvalue x;if(!valuej(&p,0,&x)||x.kind!='0')av_fail("JSON array must contain numbers");char *r=raw(x);a.data[i]=av_parse_f64(r);av_drop(av_owner(r));ws(&p);if(i+1<a.len&&!take(&p,','))av_fail("invalid JSON array");}return a;}
)AEVRIX_SRC";
inline constexpr const char* av_http_c = R"AEVRIX_SRC(/* Dynamically loaded libcurl ABI. Network use never requires Python. */
#include "av_runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif
#define HTTP_MAX (16u*1024u*1024u)
typedef struct {char *p;size_t len,cap;} bodybuf;
static size_t receive(char *ptr,size_t size,size_t nmemb,void *opaque){
    bodybuf *b=opaque;if(size&&nmemb>SIZE_MAX/size)return 0;size_t n=size*nmemb;if(n>HTTP_MAX-b->len||memchr(ptr,0,n))return 0;
    size_t need=b->len+n+1;if(need>b->cap){size_t cap=b->cap?b->cap:4096;while(cap<need)cap*=2;if(cap>HTTP_MAX+1)cap=HTTP_MAX+1;char *p=realloc(b->p,cap);if(!p)return 0;b->p=p;b->cap=cap;}
    if(n)memcpy(b->p+b->len,ptr,n);b->len+=n;if(b->p)b->p[b->len]=0;return n;
}
static void *curl_lib(void){
    const char *path=av_env("AEVRIX_CURL_LIBRARY");
#ifdef _WIN32
    if(*path){if(!(strlen(path)>=3&&path[1]==':'&&(path[2]=='\\'||path[2]=='/')))av_fail("curl library override must be absolute");void *p=(void*)LoadLibraryExA(path,NULL,LOAD_LIBRARY_SEARCH_DEFAULT_DIRS|LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR);if(p)return p;}
    else{const char *names[]={"libcurl.dll","libcurl-4.dll","curl.dll",NULL};for(int i=0;names[i];i++){void *p=(void*)LoadLibraryExA(names[i],NULL,LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);if(p)return p;}}
#else
    if(*path){if(*path!='/')av_fail("curl library override must be absolute");void *p=dlopen(path,RTLD_NOW|RTLD_LOCAL);if(p)return p;}
    else{const char *names[]={"libcurl.so.4","libcurl.so","libcurl.4.dylib","/usr/lib/libcurl.dylib","libcurl.dylib",NULL};for(int i=0;names[i];i++){void *p=dlopen(names[i],RTLD_NOW|RTLD_LOCAL);if(p)return p;}}
#endif
    av_fail("libcurl unavailable; install a compatible native libcurl or set AEVRIX_CURL_LIBRARY");
}
static void curl_close(void *p){
#ifdef _WIN32
    FreeLibrary((HMODULE)p);
#else
    dlclose(p);
#endif
}
static bool sym(void *lib,const char *name,void *out,size_t size){
#ifdef _WIN32
    FARPROC f=GetProcAddress((HMODULE)lib,name);
#else
    void *f=dlsym(lib,name);
#endif
    if(!f||sizeof f!=size)return false;memcpy(out,&f,size);return true;
}
typedef struct curl_slist curl_slist;
static const char *request(const char *url,const char *token,const char *json,uint64_t timeout){
    size_t ul=strlen(url),tl=strlen(token);bool tls=!strncmp(url,"https://",8),plain=!strncmp(url,"http://",7);
    if((!tls&&!plain)||ul>8192||tl>16384||timeout<1||timeout>300000)av_fail("HTTP URL, token or timeout invalid");
    if(tl&&!tls)av_fail("bearer credentials require HTTPS");
    const char *authority=url+(tls?8:7);if(!*authority||*authority=='/'||strcspn(authority,"/?#")==0)av_fail("HTTP host missing");
    for(const char *p=authority;*p&&*p!='/'&&*p!='?'&&*p!='#';p++)if(*p=='@'||*p=='\\')av_fail("HTTP URL credentials or invalid host");
    for(size_t i=0;i<ul;i++)if((unsigned char)url[i]<=32||(unsigned char)url[i]==127)av_fail("HTTP URL contains control or whitespace");
    for(size_t i=0;i<tl;i++)if((unsigned char)token[i]<33||(unsigned char)token[i]>126)av_fail("invalid bearer token");
    size_t jl=json?strlen(json):0;if(json&&(jl>HTTP_MAX||!av_json_valid(json)))av_fail("invalid JSON request body");
    void *lib=curl_lib();int (*global_init)(long)=NULL;void (*global_cleanup)(void)=NULL;void *(*easy_init)(void)=NULL;int (*setopt)(void*,int,...)=NULL;int (*perform)(void*)=NULL;int (*getinfo)(void*,int,...)=NULL;void (*cleanup)(void*)=NULL;curl_slist *(*append)(curl_slist*,const char*)=NULL;void (*freeall)(curl_slist*)=NULL;
#define SYM(n,x) sym(lib,n,&x,sizeof x)
    if(!SYM("curl_global_init",global_init)||!SYM("curl_global_cleanup",global_cleanup)||!SYM("curl_easy_init",easy_init)||!SYM("curl_easy_setopt",setopt)||!SYM("curl_easy_perform",perform)||!SYM("curl_easy_getinfo",getinfo)||!SYM("curl_easy_cleanup",cleanup)||!SYM("curl_slist_append",append)||!SYM("curl_slist_free_all",freeall)){curl_close(lib);av_fail("libcurl API unavailable");}
#undef SYM
    if(global_init(3L)){curl_close(lib);av_fail("libcurl initialization failed");}void *h=easy_init();if(!h){global_cleanup();curl_close(lib);av_fail("HTTP handle allocation failed");}
    bodybuf b={0};curl_slist *headers=NULL,*next;long status=0;int error=0;char *auth=NULL;
#define SET(opt,val) do{if(!error)error=setopt(h,opt,val);}while(0)
    SET(10002,url);SET(10001,&b);SET(20011,receive);SET(155,(long)timeout);SET(156,(long)(timeout<10000?timeout:10000));SET(99,1L);
    SET(64,1L);SET(81,2L);SET(52,0L);SET(181,3L);SET(10018,"Aevrix/1.0");
    if(json){SET(47,1L);SET(10015,json);SET(60,(long)jl);next=append(headers,"Content-Type: application/json");if(next)headers=next;else error=1;}
    if(tl){auth=malloc(tl+23);if(!auth)error=1;else{memcpy(auth,"Authorization: Bearer ",22);memcpy(auth+22,token,tl+1);next=append(headers,auth);if(next)headers=next;else error=1;}}
    next=append(headers,"Accept: application/json");if(next)headers=next;else error=1;
    SET(10023,headers);
#undef SET
    if(!error)error=perform(h);if(!error)error=getinfo(h,0x200002,&status);
    cleanup(h);if(headers)freeall(headers);if(auth){volatile char *p=auth;for(size_t i=0;i<tl+22;i++)p[i]=0;free(auth);}global_cleanup();curl_close(lib);
    if(error){free(b.p);av_fail("HTTP request failed (connection, TLS, timeout or response-size limit)");}
    if(status<200||status>=300){free(b.p);char msg[80];snprintf(msg,sizeof msg,"HTTP request returned status %ld",status);av_fail(msg);}
    char *result=av_alloc(b.len+1);if(b.len)memcpy(result,b.p,b.len);free(b.p);return result;
}
const char *av_http_get(const char *url,const char *token,uint64_t ms){return request(url,token,NULL,ms);}
const char *av_http_post_json(const char *url,const char *token,const char *body,uint64_t ms){return request(url,token,body,ms);}
static const char *chat_body(const char *model,const char *prompt){
    const char *m=av_json_quote(model),*p=av_json_quote(prompt);return av_concat(av_concat(av_concat(av_concat(av_concat("{\"model\":",m),",\"messages\":[{\"role\":\"user\",\"content\":"),p),"}],\"stream\":false"),"}");
}
static const char *chat(const char *url,const char *token,const char *model,const char *prompt,uint64_t ms,bool ollama){
    if(!*model)av_fail("LLM model required");av_block *mark=av_scope_mark();const char *response=av_http_post_json(url,token,chat_body(model,prompt),ms);
    const char *message=ollama?av_json_get(response,"message"):av_json_get(av_json_index(av_json_get(response,"choices"),0),"message");
    const char *s=av_json_string(av_json_get(message,"content"));av_scope_cleanup(mark,s);return s;
}
const char *av_llm_chat(const char *url,const char *token,const char *model,const char *prompt,uint64_t ms){return chat(url,token,model,prompt,ms,false);}
const char *av_ollama_chat(const char *url,const char *model,const char *prompt,uint64_t ms){return chat(url,"",model,prompt,ms,true);}
static av_f64s embed(const char *url,const char *token,const char *model,const char *input,uint64_t ms,bool ollama){
    if(!*model)av_fail("embedding model required");av_block *mark=av_scope_mark();
    const char *m=av_json_quote(model),*p=av_json_quote(input);const char *body=av_concat(av_concat(av_concat(av_concat("{\"model\":",m),",\"input\":"),p),"}");
    const char *r=av_http_post_json(url,token,body,ms);const char *vec=ollama?av_json_index(av_json_get(r,"embeddings"),0):av_json_get(av_json_index(av_json_get(r,"data"),0),"embedding");
    av_f64s a=av_json_f64_array(vec);av_scope_cleanup(mark,a.data);return a;
}
av_f64s av_llm_embed(const char *url,const char *token,const char *model,const char *text,uint64_t ms){return embed(url,token,model,text,ms,false);}
av_f64s av_ollama_embed(const char *url,const char *model,const char *text,uint64_t ms){return embed(url,"",model,text,ms,true);}
)AEVRIX_SRC";
inline constexpr const char* av_dict_c = R"AEVRIX_SRC(/* Typed string-keyed dictionaries, open addressing with bounded load.
 * Slots and copied keys/strings are accounted in the managed memory budget. */
#include "av_runtime.h"
#include <stdlib.h>
typedef union { uint64_t u64; int64_t i64; double f64; bool boolean; char *str; } av_dict_value;
typedef struct { uint64_t hash; char *key; av_dict_value value; unsigned state; } av_dict_slot;
struct av_dictionary { size_t size,used,cap; unsigned kind; av_dict_slot *slots; };
static uint64_t av_dict_hash(const char *s){
    uint64_t h=UINT64_C(14695981039346656037);
    for(;*s;s++){h^=(unsigned char)*s;h*=UINT64_C(1099511628211);}
    // Final mix protects the low bits consumed by power-of-two indexing.
    h^=h>>33;h*=UINT64_C(0xff51afd7ed558ccd);h^=h>>33;
    return h;
}
static size_t dict_find(av_dict d,const char *key,uint64_t hash,bool *found){
    size_t i=(size_t)hash&(d->cap-1),tomb=SIZE_MAX;
    for(size_t n=0;n<d->cap;n++,i=(i+1)&(d->cap-1)){
        av_dict_slot *s=&d->slots[i];
        if(s->state==0){*found=false;return tomb==SIZE_MAX?i:tomb;}
        if(s->state==2){if(tomb==SIZE_MAX)tomb=i;}
        else if(s->hash==hash&&!strcmp(s->key,key)){*found=true;return i;}
    }
    if(tomb!=SIZE_MAX){*found=false;return tomb;}av_fail("dictionary invariant failed");
}
static void dict_cleanup(void *ptr){
    av_dict d=ptr;
    // At fatal/program exit the arena reclaims each child independently.
    if(av_is_cleaning())return;
    if(d->slots){for(size_t i=0;i<d->cap;i++)if(d->slots[i].state==1){
        av_drop(av_owner(d->slots[i].key));if(d->kind==4)av_drop(av_owner(d->slots[i].value.str));
    }av_drop(av_owner(d->slots));}
}
static av_dict dict_new(unsigned kind){
    av_dict d=av_alloc(sizeof *d);d->kind=kind;av_set_finalizer(d,dict_cleanup);
    d->cap=8;d->slots=av_alloc(d->cap*sizeof(av_dict_slot));return d;
}
static void dict_resize(av_dict d,size_t capacity){
    if(capacity>SIZE_MAX/sizeof(av_dict_slot)||capacity>UINT64_C(16777216))av_fail("dictionary capacity limit exceeded");
    av_dict_slot *old=d->slots;size_t oldcap=d->cap;
    av_dict_slot *slots=av_alloc(capacity*sizeof(av_dict_slot));
    d->slots=slots;d->cap=capacity;d->used=d->size;
    for(size_t i=0;i<oldcap;i++)if(old[i].state==1){bool found;size_t ix=dict_find(d,old[i].key,old[i].hash,&found);d->slots[ix]=old[i];}
    av_drop(av_owner(old));
}
static av_dict_slot *dict_put(av_dict d,const char *key){
    uint64_t hash=av_dict_hash(key);bool found;size_t i=dict_find(d,key,hash,&found);if(found)return &d->slots[i];
    if(d->used>=d->cap-d->cap/4){size_t cap=d->size>=d->cap/2?d->cap*2:d->cap;dict_resize(d,cap);i=dict_find(d,key,hash,&found);}
    av_dict_slot *s=&d->slots[i];char *copy=av_copy(key);if(!s->state)++d->used;
    s->state=1;s->hash=hash;s->key=copy;++d->size;return s;
}
static av_dict_slot *dict_get(av_dict d,const char *key){
    bool found;size_t i=dict_find(d,key,av_dict_hash(key),&found);return found?&d->slots[i]:NULL;
}
uint64_t av_dict_len(av_dict d){return d->size;}
bool av_dict_has(av_dict d,const char *key){return dict_get(d,key)!=NULL;}
bool av_dict_remove(av_dict d,const char *key){
    av_dict_slot *s=dict_get(d,key);if(!s)return false;
    av_drop(av_owner(s->key));if(d->kind==4)av_drop(av_owner(s->value.str));
    memset(s,0,sizeof *s);s->state=2;--d->size;return true;
}
#define DICT_NUM(NAME,TYPE,FIELD,KIND) \
av_dict av_dict_##NAME(void){return dict_new(KIND);} \
void av_dict_put_##NAME(av_dict d,const char *key,TYPE value){dict_put(d,key)->value.FIELD=value;} \
TYPE av_dict_get_##NAME(av_dict d,const char *key){av_dict_slot *s=dict_get(d,key);if(!s)av_fail("dictionary key not found");return s->value.FIELD;} \
TYPE av_dict_get_or_##NAME(av_dict d,const char *key,TYPE fallback){av_dict_slot *s=dict_get(d,key);return s?s->value.FIELD:fallback;}
DICT_NUM(u64,uint64_t,u64,0)
DICT_NUM(i64,int64_t,i64,1)
DICT_NUM(f64,double,f64,2)
DICT_NUM(bool,bool,boolean,3)
av_dict av_dict_str(void){return dict_new(4);}
void av_dict_put_str(av_dict d,const char *key,const char *value){
    char *copy=av_copy(value);av_dict_slot *s=dict_put(d,key);
    av_drop(av_owner(s->value.str));s->value.str=copy;
}
const char *av_dict_get_str(av_dict d,const char *key){av_dict_slot *s=dict_get(d,key);if(!s)av_fail("dictionary key not found");return av_copy(s->value.str);}
const char *av_dict_get_or_str(av_dict d,const char *key,const char *fallback){av_dict_slot *s=dict_get(d,key);return av_copy(s?s->value.str:fallback);}
)AEVRIX_SRC";
inline constexpr const char* av_task_c = R"AEVRIX_SRC(/* Native bounded compute tasks. Workers may only execute compiler-validated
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
)AEVRIX_SRC";
}
