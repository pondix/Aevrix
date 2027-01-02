#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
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
