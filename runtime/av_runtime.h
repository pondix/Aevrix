#ifndef AV_RUNTIME_H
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
