"""Aevrix: typed data-parallel kernel compiler, C11 native-code backend."""
from __future__ import annotations
from dataclasses import dataclass
import argparse
import os
import platform
from pathlib import Path
import re
import shlex
import subprocess
import sys
import tempfile

VERSION = "1.0.0"
class CompileError(Exception): pass
@dataclass(frozen=True)
class Token:
    value: str
    line: int
    col: int
    source: str = ""

TOKEN = re.compile(r'(?P<space>\s+)|(?P<comment>//[^\n]*|\#[^\n]*)|(?P<string>"(?:[^"\\\n]|\\.)*")|(?P<number>\d+(?:\.\d+)?(?:[eE][+-]?\d+)?(?:[iu]64(?![A-Za-z0-9_]))?)|(?P<name>[A-Za-z_][A-Za-z0-9_]*)|(?P<op>->|==|!=|<=|>=|&&|\|\||<<|>>|\+=|-=|\*=|/=|%=|[(){}\[\]:;,=+*/<>!%&|^~-])')
NAME = re.compile(r'[A-Za-z_][A-Za-z0-9_]*\Z')
RESERVED = {'import','kernel','let','return','u64','f64','bool','true','false','sum','count','select'}
MAX_SOURCE=2*1024*1024
MAX_TOKENS=250_000
MAX_EXPRESSION=512_000
def lex(src,source=""):
    if len(src.encode('utf-8'))>MAX_SOURCE:raise CompileError('source exceeds 2 MiB limit')
    tokens=[]; pos=0; line=1; col=1
    while pos < len(src):
        m=TOKEN.match(src,pos)
        if not m: raise CompileError(f"{source+':' if source else ''}{line}:{col}: invalid character {src[pos]!r}")
        v=m.group()
        if m.lastgroup not in ('space','comment'):
            if len(tokens)>=MAX_TOKENS:raise CompileError('source exceeds token limit')
            tokens.append(Token(v,line,col,source))
        if '\n' in v: line+=v.count('\n'); col=len(v.rsplit('\n',1)[-1])+1
        else: col+=len(v)
        pos=m.end()
    tokens.append(Token('<eof>',line,col,source))
    return tokens

@dataclass(frozen=True,eq=False)
class Node:
    op: str
    ty: str
    vector: bool
    args: tuple = ()
    value: str = ''
    reduction: bool = False

@dataclass(frozen=True)
class Kernel:
    name: str
    params: tuple  # (name, type, vector)
    result: str
    expr: Node

PREC={'||':1,'&&':2,'|':3,'^':4,'&':5,'==':6,'!=':6,'<':7,'<=':7,'>':7,'>=':7,'<<':8,'>>':8,'+':9,'-':9,'*':10,'/':10,'%':10}
class Parser:
    def __init__(self,src="",tokens=None): self.tokens=lex(src) if tokens is None else tokens; self.i=0; self.vars={};self.intern={}
    @property
    def t(self): return self.tokens[self.i]
    def fail(self,msg,t=None):
        t=t or self.t
        raise CompileError(f"{t.source+':' if t.source else ''}{t.line}:{t.col}: {msg}")
    def take(self):
        t=self.t
        if t.value=='<eof>':self.fail('unexpected end of file',t)
        self.i+=1; return t
    def accept(self,v):
        if self.t.value==v: self.take(); return True
        return False
    def expect(self,v):
        if not self.accept(v): self.fail(f"expected {v!r}, got {self.t.value!r}")
    def ident(self):
        t=self.take()
        if not NAME.fullmatch(t.value) or t.value in RESERVED: self.fail(f"invalid identifier {t.value!r}",t)
        return t.value
    def typ(self,arrays=True):
        t=self.take()
        if t.value not in ('u64','f64','bool'): self.fail('expected u64, f64 or bool',t)
        vector=False
        if arrays and self.accept('['):
            self.expect(']'); vector=True
        return t.value,vector
    def node(self,op,ty,vector,args=(),value='',reduction=False):
        key=(op,ty,vector,args,value,reduction)
        if key not in self.intern:self.intern[key]=Node(*key)
        return self.intern[key]
    def parse(self):
        kernels=[]; names=set()
        while self.t.value!='<eof>':
            self.expect('kernel'); name=self.ident()
            if name in names: self.fail(f'duplicate kernel {name}')
            names.add(name); self.vars={};self.intern={}; params=[]; self.expect('(')
            if not self.accept(')'):
                while True:
                    p=self.ident(); self.expect(':'); ty,vec=self.typ()
                    if p in self.vars: self.fail(f'duplicate parameter {p}')
                    self.vars[p]=self.node('param',ty,vec,value=p); params.append((p,ty,vec))
                    if self.accept(')'): break
                    self.expect(',')
            self.expect('->'); result,vec=self.typ(); self.expect('{')
            while self.accept('let'):
                n=self.ident()
                if n in self.vars: self.fail(f'duplicate binding {n}')
                self.expect('='); self.vars[n]=self.expr(); self.expect(';')
            self.expect('return'); e=self.expr(); self.expect(';'); self.expect('}')
            if e.vector!=vec or e.ty!=result: self.fail(f'return must match {result}' + ('[]' if vec else ' scalar'))
            kernels.append(Kernel(name,tuple(params),result,e))
        if not kernels: self.fail('expected at least one kernel')
        return kernels
    def expr(self,minimum=1):
        t=self.take(); v=t.value
        if v=='(':
            a=self.expr(); self.expect(')')
        elif v in ('!','-','~'):
            x=self.expr(11)
            if (v=='!' and x.ty!='bool') or (v=='~' and x.ty!='u64') or (v=='-' and x.ty not in ('u64','f64')): self.fail('invalid unary operand',t)
            a=self.node('unary'+v,x.ty,x.vector,(x,),reduction=x.reduction)
        elif v in ('true','false'):
            a=self.node('literal','bool',False,value=v)
        elif re.fullmatch(r'\d+(?:\.\d+)?(?:[eE][+-]?\d+)?(?:u64)?',v):
            if v.endswith('u64'):
                v=v[:-3]
                if '.' in v or 'e' in v.lower():self.fail('integer suffix requires an integer literal',t)
            if '.' in v or 'e' in v.lower():
                import math
                if not math.isfinite(float(v)): self.fail('f64 literal outside finite range',t)
                a=self.node('literal','f64',False,value=float(v).hex())
            else:
                if int(v)>2**64-1: self.fail('u64 literal out of range',t)
                a=self.node('literal','u64',False,value=str(int(v)))
        elif v in ('sum','count','select'):
            self.expect('('); args=[self.expr()]
            while self.accept(','): args.append(self.expr())
            self.expect(')')
            if v in ('sum','count'):
                if len(args)!=1 or not args[0].vector or args[0].reduction: self.fail(f'{v} requires one non-reduced vector',t)
                if v=='sum' and args[0].ty not in ('u64','f64'): self.fail('sum requires numeric vector',t)
                if v=='count' and args[0].ty!='bool': self.fail('count requires bool vector',t)
                a=self.node(v,args[0].ty if v=='sum' else 'u64',False,tuple(args),reduction=True)
            else:
                if len(args)!=3 or args[0].ty!='bool' or args[1].ty!=args[2].ty: self.fail('select requires (bool, T, T)',t)
                vec=any(x.vector for x in args); red=any(x.reduction for x in args)
                if vec and red: self.fail('cannot broadcast a reduction into a vector',t)
                a=self.node(v,args[1].ty,vec,tuple(args),reduction=red)
        elif v in self.vars: a=self.vars[v]
        else: self.fail(f'unknown expression {v!r}',t)
        while PREC.get(self.t.value,0)>=minimum:
            t=self.take(); v=t.value; b=self.expr(PREC[v]+1)
            if a.ty!=b.ty: self.fail('operand types must match (no implicit casts)',t)
            if v in ('&&','||'):
                if a.ty!='bool': self.fail('logical operands must be bool',t)
                ty='bool'
            elif v in ('&','|','^','<<','>>'):
                if a.ty!='u64':self.fail('bitwise operators require u64',t)
                ty='u64'
            elif v in ('==','!=','<','<=','>','>='):
                if a.ty=='bool' and v not in ('==','!='): self.fail('bool only supports equality',t)
                ty='bool'
            else:
                if a.ty not in ('u64','f64'): self.fail('arithmetic operands must be numeric',t)
                if v=='/' and a.ty!='f64': self.fail('division currently supports f64 only',t)
                if v=='%': self.fail('remainder not supported',t)
                ty=a.ty
            vec=a.vector or b.vector; red=a.reduction or b.reduction
            if vec and red: self.fail('cannot broadcast a reduction into a vector',t)
            a=self.node(v,ty,vec,(a,b),reduction=red)
        return a

CT={'u64':'uint64_t','f64':'double','bool':'bool'}
def paramdecl(k):
    # Index names, not source names: prevent identifier collisions.
    p=[]
    for i,(_,ty,vec) in enumerate(k.params):
        if vec: p += [f'const {CT[ty]} *p{i}',f'size_t n{i}']
        else: p += [f'{CT[ty]} p{i}']
    return ', '.join(p+[f'{CT[k.result]} *out']+(['size_t nout'] if k.expr.vector else []))
def reductions(node,found,visited=None):
    if visited is None:visited=set()
    if node in visited:return
    visited.add(node)
    if node.op in ('sum','count'):
        if node not in found: found[node]=f'r{len(found)}'
    else:
        for a in node.args: reductions(a,found,visited)
def emit_expr(n,params,reds,memo=None):
    if memo is None:memo={}
    if n in reds:return reds[n]
    if n in memo:return memo[n]
    if n.op=='param':
        p=f'p{params[n.value]}';result=p+'[i]' if n.vector else p
    elif n.op=='literal':result='UINT64_C('+n.value+')' if n.ty=='u64' else n.value
    else:
        a=[emit_expr(x,params,reds,memo) for x in n.args]
        if sum(map(len,a))>MAX_EXPRESSION:raise CompileError('expanded kernel expression exceeds compiler limit; split the computation')
        if n.op=='select':result=f'({a[0]} ? {a[1]} : {a[2]})'
        elif n.op.startswith('unary'):result=f'({n.op[5:]}{a[0]})'
        elif n.op in ('<<','>>'):result=f'({a[0]} {n.op} ({a[1]} & UINT64_C(63)))'
        else:result=f'({a[0]} {n.op} {a[1]})'
    if len(result)>MAX_EXPRESSION:raise CompileError('expanded kernel expression exceeds compiler limit')
    memo[n]=result;return result
def lower_iteration(reds,params,indent):
    """Materialize common pure expressions only from eagerly evaluated paths.
    Never hoist a select branch or short-circuit RHS out of its condition."""
    counts={};visited=set();order=[]
    def walk(n):
        counts[n]=counts.get(n,0)+1
        if n in visited:return
        visited.add(n)
        children=n.args[:1] if n.op in ('select','&&','||') else n.args
        for child in children:walk(child)
        order.append(n)
    for n in reds:walk(n.args[0])
    subs=dict(reds);lines=[]
    for n in order:
        if counts[n]>1 and n.op not in ('literal','param'):
            val=emit_expr(n,params,subs);name=f'v{len(subs)-len(reds)}'
            lines.append(indent+f'{CT[n.ty]} {name} = {val};');subs[n]=name
    for node,name in reds.items():
        lines.append(indent+f'{name} += {emit_expr(node.args[0],params,subs)};')
    return lines
def generate_map(k,threads):
    """Fused, independent elementwise evaluation; separate output prevents aliasing."""
    vectors=[i for i,(_,_,v) in enumerate(k.params) if v]
    first=vectors[0]; n=f'n{first}'; params={p:i for i,(p,_,_) in enumerate(k.params)}
    sig=f'int av_{k.name}({paramdecl(k)})'
    job=f'avmapjob_{k.name}'; worker=f'avmapworker_{k.name}'
    code=[f'typedef struct {job} {{']
    for i,(_,ty,vec) in enumerate(k.params):
        code.append(f'    {"const " if vec else ""}{CT[ty]} {"*" if vec else ""}p{i};')
    code += [f'    {CT[k.result]} *out;', '    size_t len;',f'}} {job};',f'static void *{worker}(void *raw) {{',f'    {job} *j=raw;']
    for i,(_,ty,vec) in enumerate(k.params):
        code.append(f'    {"const " if vec else ""}{CT[ty]} {"*" if vec else ""}p{i}=j->p{i};')
    code += [f'    {CT[k.result]} *restrict out=j->out;', '    for (size_t i=0; i<j->len; ++i) {']
    # Preserve conditional evaluation; materialize only shared eagerly evaluated nodes.
    counts={};visited=set();order=[]
    def walk(node):
        counts[node]=counts.get(node,0)+1
        if node in visited:return
        visited.add(node)
        for child in (node.args[:1] if node.op in ('select','&&','||') else node.args):walk(child)
        order.append(node)
    walk(k.expr);subs={}
    for node in order:
        if counts[node]>1 and node.op not in ('literal','param'):
            val=emit_expr(node,params,subs);name=f'v{len(subs)}'
            code.append(f'        {CT[node.ty]} {name}={val};');subs[node]=name
    code += [f'        out[i]={emit_expr(k.expr,params,subs)};', '    }','    return NULL;','}']
    if threads>1:code += ['#ifdef _WIN32',f'static DWORD WINAPI {worker}_win(LPVOID raw) {{ {worker}(raw); return 0; }}','#endif']
    code += [sig+' {',f'    if (nout != {n}) return AV_LENGTH;', '    if (nout && !out) return AV_NULL;', '    if (nout > SIZE_MAX/sizeof(*out)) return AV_RANGE;']
    for i in vectors:
        if i!=first:code.append(f'    if (n{i} != {n}) return AV_LENGTH;')
        code += [f'    if (n{i} && !p{i}) return AV_NULL;',f'    if (n{i} > SIZE_MAX/sizeof(*p{i})) return AV_RANGE;',f'    if (av_ranges_overlap(out,nout*sizeof(*out),p{i},n{i}*sizeof(*p{i}))) return AV_OVERLAP;']
    code.append('    if (!nout) return AV_OK;')
    def populate(dst,offset,indent):
        return [indent+f'{dst}.p{i}=p{i}'+(' + '+offset if vec and offset else '')+';' for i,(_,_,vec) in enumerate(k.params)]+[indent+f'{dst}.out=out'+(' + '+offset if offset else '')+';']
    if threads>1:
        code += [f'    if (nout >= {threads*262144}u) {{',f'        {job} jobs[{threads}];',f'        av_thread tids[{threads}];',f'        bool started[{threads}]={{false}};',f'        size_t base=nout/{threads},rem=nout%{threads},offset=0;',f'        for (size_t j=0;j<{threads};++j) {{','            jobs[j].len=base+(j<rem);']+populate('jobs[j]','offset','            ')+['            offset+=jobs[j].len;','        }',f'        for (size_t j=1;j<{threads};++j) {{','#ifdef _WIN32',f'            tids[j]=CreateThread(NULL,0,{worker}_win,&jobs[j],0,NULL);',f'            if(tids[j]) started[j]=true; else {worker}(&jobs[j]);','#else',f'            if(pthread_create(&tids[j],NULL,{worker},&jobs[j])==0) started[j]=true; else {worker}(&jobs[j]);','#endif','        }',f'        {worker}(&jobs[0]);',f'        for(size_t j=1;j<{threads};++j) {{','#ifdef _WIN32','            if(started[j]) { if(WaitForSingleObject(tids[j],INFINITE)!=WAIT_OBJECT_0) abort(); CloseHandle(tids[j]); }','#else','            if(started[j] && pthread_join(tids[j],NULL)!=0) abort();','#endif','        }','        return AV_OK;','    }']
    code += [f'    {job} one;','    one.len=nout;']+populate('one','','    ')+[f'    {worker}(&one);','    return AV_OK;','}']
    return code

def generate(kernels, threads=1, relaxed=False):
    if not 1<=threads<=32: raise CompileError('threads must be between 1 and 32')
    import hashlib
    guard='AEVRIX_API_'+hashlib.sha256(','.join(k.name for k in kernels).encode()).hexdigest()[:16].upper()
    header=['/* Generated by Aevrix. */','#ifndef '+guard,'#define '+guard,'#include <stddef.h>','#include <stdint.h>','#include <stdbool.h>','#ifdef __cplusplus','extern "C" {','#endif','#ifndef AEVRIX_STATUS_DEFINED','#define AEVRIX_STATUS_DEFINED','enum { AV_OK = 0, AV_NULL = 1, AV_LENGTH = 2, AV_OVERLAP = 3, AV_RANGE = 4 };','#endif']
    code=['/* Generated by Aevrix. Native C11 backend. */','#include <stddef.h>','#include <stdint.h>','#include <stdbool.h>','#ifndef AEVRIX_STATUS_DEFINED','#define AEVRIX_STATUS_DEFINED','enum { AV_OK = 0, AV_NULL = 1, AV_LENGTH = 2, AV_OVERLAP = 3, AV_RANGE = 4 };','#endif']
    if threads>1: code+=['#ifdef _WIN32','#define WIN32_LEAN_AND_MEAN','#include <windows.h>','typedef HANDLE av_thread;','#else','#include <pthread.h>','typedef pthread_t av_thread;','#endif','#include <stdlib.h>']
    if any(k.expr.vector for k in kernels):
        code += ['static bool av_ranges_overlap(const void *p,size_t a,const void *q,size_t b) {',
                 '    if (!a || !b) return false;',
                 '    uintptr_t x=(uintptr_t)p,y=(uintptr_t)q;',
                 '    return x<=y ? y-x<a : x-y<b;', '}']
    for k in kernels:
        sig=f'int av_{k.name}({paramdecl(k)})'; header.append(sig+';')
        if k.expr.vector:
            code.extend(generate_map(k,threads));continue
        vectors=[i for i,(_,_,v) in enumerate(k.params) if v]
        param_idx={n:i for i,(n,_,_) in enumerate(k.params)}
        reds={}; reductions(k.expr,reds)
        parallel=threads>1 and bool(reds) and all(node.ty=='u64' or (relaxed and node.ty=='f64') for node in reds)
        job=f'avjob_{k.name}'; worker=f'avworker_{k.name}'
        if parallel:
            code += [f'typedef struct {job} {{']
            for i,(_,ty,vec) in enumerate(k.params):
                code.append(f'    {"const " if vec else ""}{CT[ty]} {"*" if vec else ""}p{i};')
            code += ['    size_t len;']+[f'    {CT[node.ty]} {name};' for node,name in reds.items()]+[f'}} {job};']
            code += [f'static void *{worker}(void *raw) {{',f'    {job} *j = raw;']
            for i,(_,ty,vec) in enumerate(k.params):
                code.append(f'    {"const " if vec else ""}{CT[ty]} {"*" if vec else ""}p{i} = j->p{i};')
            for node,name in reds.items(): code.append(f'    {CT[node.ty]} {name} = 0;')
            code += ['    for (size_t i=0; i<j->len; ++i) {']
            code.extend(lower_iteration(reds,param_idx,'        '))
            code+=['    }']+[f'    j->{name} = {name};' for name in reds.values()]+['    return NULL;','}']
        if parallel: code+=['#ifdef _WIN32',f'static DWORD WINAPI {worker}_win(LPVOID raw) {{ {worker}(raw); return 0; }}','#endif']
        code.append(sig+' {')
        code.append('    if (!out) return AV_NULL;')
        if vectors:
            first=vectors[0]
            for i in vectors:
                if i!=first: code.append(f'    if (n{i} != n{first}) return AV_LENGTH;')
                code.append(f'    if (n{i} && !p{i}) return AV_NULL;')
                code.append(f'    if (n{i} > SIZE_MAX/sizeof(*p{i})) return AV_RANGE;')
        for node,name in reds.items(): code.append(f'    {CT[node.ty]} {name} = 0;')
        if reds:
            n=f'n{vectors[0]}'
            if parallel:
                code += [f'    if ({n} >= {threads*262144}u) {{',f'        {job} jobs[{threads}];',f'        av_thread tids[{threads}];',f'        bool started[{threads}] = {{false}};',f'        size_t base = {n}/{threads}, rem = {n}%{threads}, offset=0;',f'        for (size_t j=0; j<{threads}; ++j) {{','            jobs[j].len = base + (j < rem);']
                for i,(_,ty,vec) in enumerate(k.params):
                    code.append(f'            jobs[j].p{i} = p{i}'+(' + offset;' if vec else ';'))
                code += ['            offset += jobs[j].len;','        }',f'        for (size_t j=1; j<{threads}; ++j) {{','#ifdef _WIN32',f'            tids[j]=CreateThread(NULL,0,{worker}_win,&jobs[j],0,NULL);',f'            if(tids[j]) started[j]=true; else {worker}(&jobs[j]);','#else',f'            if (pthread_create(&tids[j], NULL, {worker}, &jobs[j]) == 0) started[j] = true;',f'            else {worker}(&jobs[j]);','#endif','        }',f'        {worker}(&jobs[0]);',f'        for (size_t j=0; j<{threads}; ++j) {{','#ifdef _WIN32','            if(started[j]) { if(WaitForSingleObject(tids[j],INFINITE)!=WAIT_OBJECT_0) abort(); CloseHandle(tids[j]); }','#else','            if (started[j] && pthread_join(tids[j], NULL) != 0) abort();','#endif']
                code += [f'            {name} += jobs[j].{name};' for name in reds.values()]
                code += ['        }','    } else {']
            indent='    ' if parallel else ''
            code.append(indent+f'    for (size_t i = 0; i < {n}; ++i) {{')
            code.extend(lower_iteration(reds,param_idx,indent+'        '))
            code.append(indent+'    }')
            if parallel: code.append('    }')
        code.append(f'    *out = {emit_expr(k.expr,param_idx,reds)};')
        code.append('    return AV_OK;\n}')
    header += ['#ifdef __cplusplus','}','#endif','#endif']
    if sum(map(len,code))>16*1024*1024:raise CompileError('generated C exceeds 16 MiB')
    return '\n'.join(code)+'\n','\n'.join(header)+'\n'

def host_target():
    p=sys.platform
    for prefix,target in [('linux','linux'),('win32','windows'),('darwin','macos'),('freebsd','freebsd'),('openbsd','openbsd'),('netbsd','netbsd'),('dragonfly','dragonfly'),('sunos','illumos')]:
        if p.startswith(prefix): return target
    return p
def native_flags(native=False,fast_math=False,threads=1,target=None):
    target=target or host_target()
    archflag='-mcpu=native' if platform.machine().lower() in ('arm64','aarch64') else '-march=native'
    return ['-std=c11','-O3','-ffp-contract=off']+(['-fPIC'] if target!='windows' else [])+([archflag] if native else [])+(['-ffast-math'] if fast_math else [])+(['-pthread'] if threads>1 and target!='windows' else [])
def build_shared(code,out,cc,native=False,fast_math=False,threads=1,extra_flags=(),target=None):
    out=Path(out).resolve()
    out.parent.mkdir(parents=True,exist_ok=True)
    target=target or host_target()
    flags=native_flags(native,fast_math,threads,target)+list(extra_flags)
    shared='-dynamiclib' if target=='macos' else '-shared'
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        tmp=Path(tmp); c=tmp/'kernel.c'; target=tmp/out.name
        c.write_text(code,encoding='utf-8')
        subprocess.run(shlex.split(cc)+flags+[shared]+(['-Wl,--export-all-symbols'] if target.suffix=='.dll' else [])+[str(c),'-o',str(target)],check=True)
        os.replace(target,out)
