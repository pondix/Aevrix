/* Typed string-keyed dictionaries, open addressing with bounded load.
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
