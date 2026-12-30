#include "av_runtime.h"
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
