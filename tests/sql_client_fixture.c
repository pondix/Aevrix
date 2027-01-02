/* Deterministic ABI fixture; not a live PostgreSQL or MySQL server. */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#ifdef _WIN32
#define EXPORT __declspec(dllexport)
#else
#define EXPORT
#endif
typedef struct pg_conn { int calls, row, active, single, transaction, saved_calls; } PGconn;
typedef struct pg_result { int status, row, fields; } PGresult;
static PGresult *result(int status,int row,int fields){PGresult *r=calloc(1,sizeof *r);r->status=status;r->row=row;r->fields=fields;return r;}
EXPORT PGconn *PQconnectdb(const char *dsn){return !strcmp(dsn,"fixture")?calloc(1,sizeof(PGconn)):NULL;}
EXPORT int PQstatus(const PGconn *p){return !p;}
EXPORT void PQfinish(PGconn *p){free(p);}
EXPORT PGresult *PQexecParams(PGconn *p,const char *q,int n,const unsigned int *types,const char *const *values,const int *lengths,const int *formats,int format){
    (void)types;(void)lengths;(void)formats;(void)format;
    if(p->active)return result(7,0,0);
    if(!strcmp(q,"BEGIN")&&n==0&&!p->transaction){p->transaction=1;p->saved_calls=p->calls;return result(1,0,0);}
    if((!strcmp(q,"COMMIT")||!strcmp(q,"ROLLBACK"))&&n==0&&p->transaction){
        if(!strcmp(q,"ROLLBACK"))p->calls=p->saved_calls;p->transaction=0;return result(1,0,0);
    }
    if(((!strcmp(q,"WRITE3")&&n==3)||(!strcmp(q,"WRITE4")&&n==4))&&
       !strcmp(values[0],"a")&&!strcmp(values[1],"b")&&!strcmp(values[2],"c")&&(n==3||!strcmp(values[3],"d"))){++p->calls;return result(1,0,0);}
    if(!strcmp(q,"WRITE")&&n==2&&!strcmp(values[0],"x'")&&!strcmp(values[1],"b\\c")){++p->calls;return result(1,0,0);}
    return result(7,0,0);
}
EXPORT int PQsendQueryParams(PGconn *p,const char *q,int n,const unsigned int *types,const char *const *values,const int *lengths,const int *formats,int format){
    (void)types;(void)lengths;(void)formats;(void)format;
    if(p->active||p->calls!=1)return 0;
    if(!((!strcmp(q,"READ")&&n==2)||(!strcmp(q,"READ3")&&n==3)||(!strcmp(q,"READ4")&&n==4)))return 0;
    if(strcmp(values[0],"a")||strcmp(values[1],"b")||(n>=3&&strcmp(values[2],"c"))||(n==4&&strcmp(values[3],"d")))return 0;
    p->active=1;p->row=0;p->single=0;return 1;
}
EXPORT int PQsetSingleRowMode(PGconn *p){p->single=1;return 1;}
EXPORT PGresult *PQgetResult(PGconn *p){
    if(!p->active||!p->single)return NULL;
    if(p->row<2)return result(9,p->row++,2);
    if(p->row++==2)return result(2,0,2);
    p->active=0;return NULL;
}
EXPORT int PQresultStatus(const PGresult *r){return r->status;}
EXPORT int PQnfields(const PGresult *r){return r->fields;}
EXPORT int PQgetisnull(const PGresult *r,int row,int col){(void)row;return r->row==1&&col==1;}
EXPORT char *PQgetvalue(const PGresult *r,int row,int col){(void)row;return col==0?(r->row==0?"one":"two"):"value";}
EXPORT int PQgetlength(const PGresult *r,int row,int col){return (int)strlen(PQgetvalue(r,row,col));}
EXPORT char *PQcmdTuples(PGresult *r){(void)r;return "1";}
EXPORT void PQclear(PGresult *r){free(r);}

typedef struct st_mysql {int writes,prepared,reading,phase,error,transaction,saved_writes;char query[40];char p0[40],p1[40],p2[40],p3[40];} MYSQL;
typedef struct st_mysql_res {MYSQL *db;int row;char *values[2];unsigned long lengths[2];} MYSQL_RES;
EXPORT MYSQL *mysql_init(MYSQL *m){return m?m:calloc(1,sizeof(MYSQL));}
EXPORT MYSQL *mysql_real_connect(MYSQL *m,const char *host,const char *u,const char *pw,const char *db,unsigned int port,const char *sock,unsigned long flags){(void)host;(void)u;(void)pw;(void)port;(void)sock;(void)flags;return !strcmp(db,"fixture")?m:NULL;}
EXPORT int mysql_set_character_set(MYSQL *m,const char *s){(void)m;return strcmp(s,"utf8mb4");}
EXPORT void mysql_close(MYSQL *m){free(m);}
static int quoted(const char *q,const char *prefix,char *dst,size_t cap){
    size_t n=strlen(prefix);if(strncmp(q,prefix,n))return 0;q+=n;const char *end=strchr(q,'\'');if(!end||(size_t)(end-q)>=cap)return -1;memcpy(dst,q,(size_t)(end-q));dst[end-q]=0;return 1;
}
EXPORT int mysql_real_query(MYSQL *m,const char *q,unsigned long n){
    (void)n;if(m->reading)return 1;
    if(!strcmp(q,"START TRANSACTION")&&!m->transaction){m->transaction=1;m->saved_writes=m->writes;return 0;}
    if((!strcmp(q,"COMMIT")||!strcmp(q,"ROLLBACK"))&&m->transaction){if(!strcmp(q,"ROLLBACK"))m->writes=m->saved_writes;m->transaction=0;return 0;}
    int x=quoted(q,"SET @av_sql = CONVERT(X'",m->query,sizeof m->query);if(x)return x<0;
    x=quoted(q,"SET @av_param0 = CONVERT(X'",m->p0,sizeof m->p0);if(x)return x<0;
    x=quoted(q,"SET @av_param1 = CONVERT(X'",m->p1,sizeof m->p1);if(x)return x<0;
    x=quoted(q,"SET @av_param2 = CONVERT(X'",m->p2,sizeof m->p2);if(x)return x<0;
    x=quoted(q,"SET @av_param3 = CONVERT(X'",m->p3,sizeof m->p3);if(x)return x<0;
    if(!strcmp(q,"PREPARE av_stmt FROM @av_sql")){m->prepared=1;return 0;}
    if(!strcmp(q,"DEALLOCATE PREPARE av_stmt")){m->prepared=0;m->phase=0;return 0;}
    if(!m->prepared)return 1;
    int count=!strcmp(q,"EXECUTE av_stmt USING @av_param0, @av_param1")?2:
        !strcmp(q,"EXECUTE av_stmt USING @av_param0, @av_param1, @av_param2")?3:
        !strcmp(q,"EXECUTE av_stmt USING @av_param0, @av_param1, @av_param2, @av_param3")?4:0;
    if(count>=3&&!strcmp(m->p0,"61")&&!strcmp(m->p1,"62")&&!strcmp(m->p2,"63")&&(count==3||!strcmp(m->p3,"64"))){
        if((count==3&&!strcmp(m->query,"575249544533"))||(count==4&&!strcmp(m->query,"575249544534"))){++m->writes;m->phase=1;return 0;}
        if(m->writes==1&&((count==3&&!strcmp(m->query,"5245414433"))||(count==4&&!strcmp(m->query,"5245414434")))){m->phase=2;return 0;}
    }
    if(count!=2)return 1;
    if(!strcmp(m->query,"5752495445")&&!strcmp(m->p0,"7827")&&!strcmp(m->p1,"625C63")){++m->writes;m->phase=1;return 0;}
    if(!strcmp(m->query,"52454144")&&!strcmp(m->p0,"61")&&!strcmp(m->p1,"62")&&m->writes==1){m->phase=2;return 0;}
    return 1;
}
EXPORT unsigned int mysql_field_count(MYSQL *m){return m->phase==2?2:0;}
EXPORT MYSQL_RES *mysql_use_result(MYSQL *m){if(m->phase!=2)return NULL;MYSQL_RES *r=calloc(1,sizeof *r);r->db=m;m->reading=1;return r;}
EXPORT char **mysql_fetch_row(MYSQL_RES *r){if(r->row>=2)return NULL;r->values[0]=r->row?"two":"one";r->values[1]=r->row?NULL:"value";r->lengths[0]=3;r->lengths[1]=r->row?0:5;r->row++;return r->values;}
EXPORT unsigned long *mysql_fetch_lengths(MYSQL_RES *r){return r->lengths;}
EXPORT void mysql_free_result(MYSQL_RES *r){r->db->reading=0;free(r);}
EXPORT unsigned long long mysql_affected_rows(MYSQL *m){return m->phase==1?1:0;}
EXPORT unsigned int mysql_errno(MYSQL *m){return (unsigned int)m->error;}
