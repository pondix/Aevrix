#include "av_runtime.h"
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
