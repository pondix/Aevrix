#define _POSIX_C_SOURCE 200809L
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
