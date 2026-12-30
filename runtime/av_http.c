/* Dynamically loaded libcurl ABI. Network use never requires Python. */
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
