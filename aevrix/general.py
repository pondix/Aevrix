"""General-purpose Aevrix compiler, lowering typed functions to C11."""
from dataclasses import dataclass
import json
import math
import re
from .compiler import lex, CompileError, PREC, NAME, CT
TYPES = {**CT, 'str':'av_str', 'void':'void', 'i64':'int64_t', 'u64s':'av_u64s', 'f64s':'av_f64s','sqlite':'av_sqlite','stmt':'av_stmt'}
BUILTINS = {
 'str_contains': [('str', 'str'), 'bool', 'av_str_contains'],
 'str_starts': [('str', 'str'), 'bool', 'av_str_starts'],
 'str_ends': [('str', 'str'), 'bool', 'av_str_ends'],
 'str_find': [('str', 'str'), 'u64', 'av_str_find'],
 'str_slice': [('str', 'u64', 'u64'), 'str', 'av_str_slice'],
 'str_lower': [('str',), 'str', 'av_str_lower'],
 'str_upper': [('str',), 'str', 'av_str_upper'],
 'str_trim': [('str',), 'str', 'av_str_trim'],
 'str_repeat': [('str', 'u64'), 'str', 'av_str_repeat'],
 'str_replace': [('str', 'str', 'str'), 'str', 'av_str_replace'],
 'parse_i64': [('str',), 'i64', 'av_parse_i64'],
 'i64_str': [('i64',), 'str', 'av_i64_str'],
 'parse_f64': [('str',), 'f64', 'av_parse_f64'],
 'f64_str': [('f64',), 'str', 'av_f64_str'],
 'finite': [('f64',), 'bool', 'av_finite'],
 'u64_f64': [('u64',), 'f64', 'av_u64_f64'],
 'i64_f64': [('i64',), 'f64', 'av_i64_f64'],
 'f64_u64': [('f64',), 'u64', 'av_f64_u64'],
 'f64_i64': [('f64',), 'i64', 'av_f64_i64'],
 'math_sqrt': [('f64',), 'f64', 'av_math_sqrt'],
 'math_log': [('f64',), 'f64', 'av_math_log'],
 'math_exp': [('f64',), 'f64', 'av_math_exp'],
 'math_sin': [('f64',), 'f64', 'av_math_sin'],
 'math_cos': [('f64',), 'f64', 'av_math_cos'],
 'math_tan': [('f64',), 'f64', 'av_math_tan'],
 'math_floor': [('f64',), 'f64', 'av_math_floor'],
 'math_ceil': [('f64',), 'f64', 'av_math_ceil'],
 'math_round': [('f64',), 'f64', 'av_math_round'],
 'math_abs': [('f64',), 'f64', 'av_math_abs'],
 'math_pow': [('f64', 'f64'), 'f64', 'av_math_pow'],
 'math_atan2': [('f64', 'f64'), 'f64', 'av_math_atan2'],
 'math_pi': [(), 'f64', 'av_math_pi'],
 'bit_count': [('u64',), 'u64', 'av_bit_count'],
 'bit_clz': [('u64',), 'u64', 'av_bit_clz'],
 'bit_ctz': [('u64',), 'u64', 'av_bit_ctz'],
 'fill_u64': [('u64s', 'u64'), 'void', 'av_fill_u64'],
 'slice_u64': [('u64s', 'u64', 'u64'), 'u64s', 'av_slice_u64'],
 'clone_u64': [('u64s',), 'u64s', 'av_clone_u64'],
 'sort_u64': [('u64s',), 'void', 'av_sort_u64'],
 'sum_u64': [('u64s',), 'u64', 'av_sum_u64'],
 'fill_f64': [('f64s', 'f64'), 'void', 'av_fill_f64'],
 'slice_f64': [('f64s', 'u64', 'u64'), 'f64s', 'av_slice_f64'],
 'clone_f64': [('f64s',), 'f64s', 'av_clone_f64'],
 'sort_f64': [('f64s',), 'void', 'av_sort_f64'],
 'sum_f64': [('f64s',), 'f64', 'av_sum_f64'],
 'search_u64': [('u64s', 'u64'), 'u64', 'av_search_u64'],
 'dot_f64': [('f64s', 'f64s'), 'f64', 'av_dot_f64'],
 'file_exists': [('str',), 'bool', 'av_file_exists'],
 'dir_exists': [('str',), 'bool', 'av_dir_exists'],
 'dir_create': [('str',), 'bool', 'av_dir_create'],
 'file_remove': [('str',), 'bool', 'av_file_remove'],
 'file_size': [('str',), 'u64', 'av_file_size'],
 'file_append': [('str', 'str'), 'void', 'av_file_append'],
 'path_join': [('str', 'str'), 'str', 'av_path_join'],
 'cwd': [(), 'str', 'av_cwd'],
 'os_name': [(), 'str', 'av_os_name'],
 'arch_name': [(), 'str', 'av_arch_name'],
 'unix_ms': [(), 'u64', 'av_unix_ms'],
 'monotonic_ns': [(), 'u64', 'av_monotonic_ns'],
 'cpu_count': [(), 'u64', 'av_cpu_count'],
 'sleep_ms': [('u64',), 'void', 'av_sleep_ms'],
 'json_valid': [('str',), 'bool', 'av_json_valid'],
 'json_quote': [('str',), 'str', 'av_json_quote'],
 'json_string': [('str',), 'str', 'av_json_string'],
 'json_kind': [('str',), 'str', 'av_json_kind'],
 'json_has': [('str', 'str'), 'bool', 'av_json_has'],
 'json_get': [('str', 'str'), 'str', 'av_json_get'],
 'json_index': [('str', 'u64'), 'str', 'av_json_index'],
 'json_length': [('str',), 'u64', 'av_json_length'],
 'json_f64_array': [('str',), 'f64s', 'av_json_f64_array'],
 'http_get': [('str', 'str', 'u64'), 'str', 'av_http_get'],
 'http_post_json': [('str', 'str', 'str', 'u64'), 'str', 'av_http_post_json'],
 'llm_chat': [('str', 'str', 'str', 'str', 'u64'), 'str', 'av_llm_chat'],
 'ollama_chat': [('str', 'str', 'str', 'u64'), 'str', 'av_ollama_chat'],
 'llm_embed': [('str', 'str', 'str', 'str', 'u64'), 'f64s', 'av_llm_embed'],
 'ollama_embed': [('str', 'str', 'str', 'u64'), 'f64s', 'av_ollama_embed'],
 'sqlite_prepare': [('sqlite', 'str'), 'stmt', 'av_sqlite_prepare'],
 'sqlite_bind_str': [('stmt', 'u64', 'str'), 'void', 'av_sqlite_bind_str'],
 'sqlite_bind_i64': [('stmt', 'u64', 'i64'), 'void', 'av_sqlite_bind_i64'],
 'sqlite_bind_u64': [('stmt', 'u64', 'u64'), 'void', 'av_sqlite_bind_u64'],
 'sqlite_bind_f64': [('stmt', 'u64', 'f64'), 'void', 'av_sqlite_bind_f64'],
 'sqlite_bind_null': [('stmt', 'u64'), 'void', 'av_sqlite_bind_null'],
 'sqlite_reset': [('stmt',), 'void', 'av_sqlite_reset'],
 'sqlite_step': [('stmt',), 'bool', 'av_sqlite_step'],
 'sqlite_execute': [('stmt',), 'u64', 'av_sqlite_execute'],
 'sqlite_column_count': [('stmt',), 'u64', 'av_sqlite_column_count'],
 'sqlite_column_is_null': [('stmt', 'u64'), 'bool', 'av_sqlite_column_is_null'],
 'sqlite_column_str': [('stmt', 'u64'), 'str', 'av_sqlite_column_str'],
 'sqlite_column_i64': [('stmt', 'u64'), 'i64', 'av_sqlite_column_i64'],
 'sqlite_column_u64': [('stmt', 'u64'), 'u64', 'av_sqlite_column_u64'],
 'sqlite_column_f64': [('stmt', 'u64'), 'f64', 'av_sqlite_column_f64'],
 'sqlite_open': [('str',), 'sqlite', 'av_sqlite_open'],
 'sqlite_exec': [('sqlite','str','str'), 'u64', 'av_sqlite_exec'],
 'sqlite_exec0': [('sqlite','str'), 'u64', 'av_sqlite_exec0'],
 'sqlite_scalar': [('sqlite','str','str'), 'str', 'av_sqlite_scalar'],
 'sqlite_scalar0': [('sqlite','str'), 'str', 'av_sqlite_scalar0'],
 'sqlite_begin': [('sqlite',), 'void', 'av_sqlite_begin'],
 'sqlite_commit': [('sqlite',), 'void', 'av_sqlite_commit'],
 'sqlite_rollback': [('sqlite',), 'void', 'av_sqlite_rollback'],
 'memory_live': [(), 'u64', 'av_memory_live'],
 'memory_peak': [(), 'u64', 'av_memory_peak'],
 'to_i64': [('u64',), 'i64', 'av_to_i64'],
 'to_u64': [('i64',), 'u64', 'av_to_u64'],
 'print_i64': [('i64',), 'void', 'av_print_i64'],
 'read_stdin': [('u64',), 'str', 'av_read_stdin'],
 'db_command': [('str','str','str'), 'str', 'av_db_command'],
 'array_u64': [('u64',), 'u64s', 'av_array_u64'],
 'array_f64': [('u64',), 'f64s', 'av_array_f64'],
 'get_u64': [('u64s','u64'), 'u64', 'av_get_u64'],
 'get_f64': [('f64s','u64'), 'f64', 'av_get_f64'],
 'set_u64': [('u64s','u64','u64'), 'void', 'av_set_u64'],
 'set_f64': [('f64s','u64','f64'), 'void', 'av_set_f64'],
 'size_u64': [('u64s',), 'u64', 'av_size_u64'],
 'size_f64': [('f64s',), 'u64', 'av_size_f64'],
 'print': [('str',), 'void', 'av_print'],
 'print_u64': [('u64',), 'void', 'av_print_u64'],
 'print_f64': [('f64',), 'void', 'av_print_f64'],
 'write': [('str',), 'void', 'av_write'],
 'arg': [('u64',), 'str', 'av_arg'],
 'argc': [(), 'u64', 'av_argc'],
 'env': [('str',), 'str', 'av_env'],
 'concat': [('str','str'), 'str', 'av_concat'],
 'length': [('str',), 'u64', 'av_length'],
 'to_str': [('u64',), 'str', 'av_to_str'],
 'parse_u64': [('str',), 'u64', 'av_parse_u64'],
 'read_file': [('str',), 'str', 'av_read_file'],
 'write_file': [('str','str'), 'void', 'av_write_file'],
 'db_exec': [('str','str','str','str'), 'u64', 'av_db_exec'],
 'db_scalar': [('str','str','str','str'), 'str', 'av_db_scalar'],
 'db_exec0': [('str','str','str'), 'u64', 'av_db_exec0'],
 'db_scalar0': [('str','str','str'), 'str', 'av_db_scalar0'],
}
MANAGED={'str','u64s','f64s','sqlite','stmt'}
RESERVED=set(TYPES)|set(BUILTINS)|{'import','fn','kernel','let','var','return','if','else','while','for','in','range','break','continue','true','false'}
@dataclass(frozen=True)
class Expr:
    ty: str
    c: str
    pre: tuple = ()
    owned: tuple = ()
@dataclass
class Function:
    name: str
    params: list
    result: str
    body: list
    @property
    def signature(self):
        return f'{TYPES[self.result]} avg_{self.name}('+(', '.join(f'{TYPES[t]} v_{n}' for n,t in self.params) or 'void')+')'
def cstr(value):
    # All bytes explicitly escaped for unambiguous UTF-8 C string literals.
    if '\x00' in value: raise ValueError('NUL is not supported in str')
    return '"'+''.join(f'\\{b:03o}' for b in value.encode('utf-8'))+'"'

class GeneralParser:
    def __init__(self,src="",tokens=None):
        self.tokens=lex(src) if tokens is None else tokens; self.i=0; self.funcs={}; self.vars={}; self.result='void'; self.next_var=0; self.externs={}; self.scopes=[];self.loops=[]
    @property
    def t(self): return self.tokens[self.i]
    def fail(self,m,t=None):
        t=t or self.t
        raise CompileError(f"{t.source+':' if t.source else ''}{t.line}:{t.col}: {m}")
    def take(self):
        if self.t.value=='<eof>': self.fail('unexpected end of file')
        t=self.t; self.i+=1; return t
    def accept(self,v):
        if self.t.value==v: self.take(); return True
        return False
    def expect(self,v):
        if not self.accept(v): self.fail(f'expected {v!r}, got {self.t.value!r}')
    def ident(self):
        t=self.take()
        if not NAME.fullmatch(t.value) or t.value in RESERVED: self.fail(f'invalid identifier {t.value!r}',t)
        return t.value
    def typ(self,void=False):
        t=self.take()
        if t.value not in TYPES or (t.value=='void' and not void): self.fail('invalid type',t)
        return t.value
    def signature(self):
        self.expect('fn'); n=self.ident(); self.expect('('); params=[]
        if not self.accept(')'):
            while True:
                p=self.ident(); self.expect(':'); t=self.typ()
                if p in [x for x,_ in params]: self.fail(f'duplicate parameter {p}')
                params.append((p,t))
                if self.accept(')'): break
                self.expect(',')
        self.expect('->'); result=self.typ(True)
        return n,params,result
    def parse(self):
        # Declaration pass supports forward calls and recursion.
        while self.t.value!='<eof>':
            n,p,r=self.signature()
            if n in self.funcs or n in self.externs: self.fail(f'duplicate function {n}')
            self.funcs[n]=Function(n,p,r,[])
            self.expect('{'); depth=1
            while depth:
                v=self.take().value
                if v=='{': depth+=1
                elif v=='}': depth-=1
        self.i=0
        if not self.funcs: self.fail('expected a function')
        while self.t.value!='<eof>':
            n,p,r=self.signature(); self.result=r
            self.vars={name:(t,f'v_{name}',False) for name,t in p}; self.scopes=[];self.loops=[]
            body,returns=self.block()
            if r!='void' and not returns: self.fail(f'function {n} may finish without returning')
            self.funcs[n].body=['av_enter();']+body+([] if returns else ['av_leave();'])
        return list(self.funcs.values())
    @staticmethod
    def release(values):
        return [f'av_release_{ty}({cn});' for ty,cn in reversed(values)]
    def live(self,first=0):
        return [v for scope in self.scopes[first:] for v in scope]
    def fresh(self):
        self.next_var+=1;return f'l{self.next_var}'
    def block(self):
        self.expect('{'); old=self.vars.copy(); result=[]; guaranteed=False
        self.scopes.append([])
        while not self.accept('}'):
            if guaranteed: self.fail('unreachable statement')
            lines,ret=self.statement(); result+=lines; guaranteed=ret
        locals_=self.scopes.pop();self.vars=old
        if not guaranteed: result+=self.release(locals_)
        return result,guaranteed
    def temp(self,ty,code,pre=(),owned=()):
        if ty=='void': return Expr(ty,code,tuple(pre),tuple(owned))
        cn=self.fresh()
        return Expr(ty,cn,tuple(pre)+(f'{TYPES[ty]} {cn} = {code};',),tuple(owned)+(((ty,cn),) if ty in MANAGED else ()))
    def eval_scalar(self,e):
        cn=self.fresh()
        return cn,list(e.pre)+[f'{TYPES[e.ty]} {cn} = {e.c};']+self.release(e.owned)
    def statement(self):
        if self.t.value in ('let','var'):
            mutable=self.take().value=='var'; n=self.ident()
            if n in self.vars: self.fail(f'duplicate variable {n}')
            declared=self.typ() if self.accept(':') else None
            self.expect('='); e=self.expr(); self.expect(';')
            if e.ty=='void' or (declared and declared!=e.ty): self.fail('invalid initializer type')
            cn=self.fresh();self.vars[n]=(e.ty,cn,mutable)
            val=f'av_retain_{e.ty}({e.c})' if e.ty in MANAGED else e.c
            if e.ty in MANAGED:self.scopes[-1].append((e.ty,cn))
            return list(e.pre)+[f'{TYPES[e.ty]} {cn} = {val};']+self.release(e.owned),False
        if self.accept('return'):
            if self.accept(';'):
                if self.result!='void': self.fail('return value required')
                return self.release(self.live())+['av_leave();','return;'],True
            e=self.expr(); self.expect(';')
            if e.ty!=self.result or e.ty=='void': self.fail(f'expected return type {self.result}')
            cn=self.fresh();val=f'av_retain_{e.ty}({e.c})' if e.ty in MANAGED else e.c
            return list(e.pre)+[f'{TYPES[e.ty]} {cn} = {val};']+self.release(e.owned)+self.release(self.live())+['av_leave();',f'return {cn};'],True
        if self.accept('if'):
            self.expect('('); cond=self.expr(); self.expect(')')
            if cond.ty!='bool': self.fail('if condition must be bool')
            cn,pre=self.eval_scalar(cond)
            body,r1=self.block(); lines=pre+[f'if ({cn}) {{']+['    '+x for x in body]+['}']
            r2=False
            if self.accept('else'):
                other,r2=self.block(); lines+=['else {']+['    '+x for x in other]+['}']
            return lines,r1 and r2
        if self.accept('while'):
            self.expect('('); cond=self.expr(); self.expect(')')
            if cond.ty!='bool': self.fail('while condition must be bool')
            cn,pre=self.eval_scalar(cond)
            self.loops.append(len(self.scopes));body,_=self.block();self.loops.pop()
            return ['while (true) {']+['    '+x for x in pre]+[f'    if (!({cn})) break;']+['    '+x for x in body]+['}'],False
        if self.accept('for'):
            self.expect('('); n=self.ident();self.expect('in');self.expect('range');self.expect('(')
            start=self.expr();self.expect(',');end=self.expr();self.expect(')');self.expect(')')
            if start.ty!='u64' or end.ty!='u64':self.fail('range bounds must be u64')
            if n in self.vars:self.fail(f'duplicate variable {n}')
            lo,pre=self.eval_scalar(start);hi,after=self.eval_scalar(end);cn=self.fresh()
            self.vars[n]=('u64',cn,False)
            self.loops.append(len(self.scopes));body,_=self.block();self.loops.pop();del self.vars[n]
            return pre+after+[f'for (uint64_t {cn}={lo}; {cn}<{hi}; ++{cn}) {{']+['    '+x for x in body]+['}'],False
        if self.t.value in ('break','continue'):
            v=self.take().value;self.expect(';')
            if not self.loops:self.fail(f'{v} outside loop')
            return self.release(self.live(self.loops[-1]))+[v+';'],True
        if self.t.value in self.vars and self.tokens[self.i+1].value=='[':
            name=self.take().value;ty,cn,_=self.vars[name]
            if ty not in ('u64s','f64s'):self.fail('indexing requires an array')
            self.expect('[');idx=self.expr();self.expect(']');self.expect('=');e=self.expr();self.expect(';')
            if idx.ty!='u64' or e.ty!=ty[:-1]:self.fail('array index or element type mismatch')
            return list(idx.pre)+list(e.pre)+[f'av_set_{ty[:-1]}({cn}, {idx.c}, {e.c});']+self.release(idx.owned+e.owned),False
        if self.t.value in self.vars and self.tokens[self.i+1].value=='=':
            name=self.take().value; self.expect('='); e=self.expr(); self.expect(';')
            ty,cn,mutable=self.vars[name]
            if not mutable or ty!=e.ty: self.fail('assignment requires a mutable variable of matching type')
            lines=list(e.pre)
            if ty in MANAGED:
                tmp=self.fresh();lines += [f'{TYPES[ty]} {tmp}=av_retain_{ty}({e.c});',f'av_release_{ty}({cn});',f'{cn}={tmp};']
            else:lines += [f'{cn} = {e.c};']
            return lines+self.release(e.owned),False
        e=self.expr(); self.expect(';')
        if e.ty!='void': self.fail('unused non-void expression; bind its result')
        return list(e.pre)+[e.c+';']+self.release(e.owned),False
    def expr(self,minimum=1):
        t=self.take(); v=t.value
        if v=='(':
            a=self.expr(); self.expect(')')
        elif v in ('!','-','~'):
            x=self.expr(11)
            if (v=='!' and x.ty!='bool') or (v=='~' and x.ty!='u64') or (v=='-' and x.ty not in ('u64','f64','i64')): self.fail('invalid unary operand',t)
            a=self.temp(x.ty,f'av_ineg({x.c})' if v=='-' and x.ty=='i64' else f'({v}{x.c})',x.pre,x.owned)
        elif v in ('true','false'): a=Expr('bool',v)
        elif v.startswith('"'):
            try: a=Expr('str','av_borrow('+cstr(json.loads(v))+')')
            except (ValueError,UnicodeError) as exc: self.fail(f'invalid string literal: {exc}',t)
        elif re.fullmatch(r'\d+(?:\.\d+)?(?:[eE][+-]?\d+)?',v):
            if '.' in v or 'e' in v.lower():
                f=float(v)
                if not math.isfinite(f): self.fail('nonfinite literal',t)
                a=Expr('f64',f.hex())
            else:
                x=int(v)
                if x>2**64-1: self.fail('u64 literal out of range',t)
                a=Expr('u64',f'UINT64_C({x})')
        elif v in self.vars:
            ty,cn,_=self.vars[v]; a=Expr(ty,cn)
        elif v in self.funcs or v in BUILTINS or v in self.externs:
            if v in BUILTINS: params,result,cn=BUILTINS[v]
            elif v in self.externs: params,result,cn=self.externs[v]
            else:
                f=self.funcs[v]; params=tuple(ty for _,ty in f.params); result=f.result; cn='avg_'+v
            self.expect('('); args=[]
            if not self.accept(')'):
                while True:
                    args.append(self.expr())
                    if self.accept(')'): break
                    self.expect(',')
            if v=='print' and len(args)==1 and args[0].ty in ('str','u64','f64','bool','i64'):
                params=(args[0].ty,); cn={'str':'av_print','u64':'av_print_u64','f64':'av_print_f64','bool':'av_print_bool','i64':'av_print_i64'}[args[0].ty]
            if tuple(x.ty for x in args)!=params: self.fail(f'{v} expects ({", ".join(params)})',t)
            raw=v in BUILTINS
            code=cn+'('+', '.join(x.c+'.data' if raw and x.ty=='str' else x.c for x in args)+')'
            if raw and result=='str':code=('av_borrow' if v in ('arg','env') else 'av_take_str')+'('+code+')'
            a=self.temp(result,code,tuple(line for x in args for line in x.pre),tuple(item for x in args for item in x.owned))
        else: self.fail(f'unknown expression {v!r}',t)
        while self.accept('['):
            i=self.expr();self.expect(']')
            if a.ty not in ('u64s','f64s') or i.ty!='u64':self.fail('numeric array and u64 index required')
            a=self.temp(a.ty[:-1],f'av_get_{a.ty[:-1]}({a.c}, {i.c})',a.pre+i.pre,a.owned+i.owned)
        while PREC.get(self.t.value,0)>=minimum:
            t=self.take(); op=t.value; b=self.expr(PREC[op]+1)
            if a.ty!=b.ty or a.ty=='void': self.fail('operand types must match',t)
            if a.ty in ('u64s','f64s','sqlite','stmt'): self.fail('managed handles cannot be compared',t)
            if a.ty=='str':
                if op not in ('==','!='): self.fail('strings only support equality; use concat()',t)
                a=self.temp('bool',f'(strcmp({a.c}.data, {b.c}.data) {op} 0)',a.pre+b.pre,a.owned+b.owned); continue
            if op in ('&&','||'):
                if a.ty!='bool': self.fail('logical operands must be bool',t)
                prev=self.temp('bool',a.c,a.pre)
                guard=prev.c if op=='&&' else '!'+prev.c
                pre=prev.pre+tuple(self.release(a.owned))+(f'if ({guard}) {{',)+tuple('    '+line for line in b.pre)+(f'    {prev.c} = {b.c};',)+tuple('    '+line for line in self.release(b.owned))+('}',)
                a=Expr('bool',prev.c,pre);continue
            elif op in ('&','|','^','<<','>>'):
                if a.ty!='u64':self.fail('bitwise operators require u64',t)
                if op in ('<<','>>'):
                    a=self.temp('u64',f'({a.c} {op} ({b.c} & UINT64_C(63)))',a.pre+b.pre,a.owned+b.owned);continue
                ty='u64'
            elif op in ('==','!=','<','<=','>','>='):
                if a.ty=='bool' and op not in ('==','!='): self.fail('invalid bool comparison',t)
                ty='bool'
            else:
                if a.ty not in ('u64','f64','i64'): self.fail('numeric operands required',t)
                if a.ty=='i64':
                    name={'+':'add','-':'sub','*':'mul','/':'div','%':'mod'}[op]
                    a=self.temp('i64',f'av_i{name}({a.c}, {b.c})',a.pre+b.pre,a.owned+b.owned); continue
                if op=='%' and a.ty!='u64': self.fail('remainder requires u64',t)
                if op in ('/','%') and a.ty=='u64':
                    a=self.temp('u64',f'av_{"div" if op=="/" else "mod"}({a.c}, {b.c})',a.pre+b.pre,a.owned+b.owned); continue
                ty=a.ty
            a=self.temp(ty,f'({a.c} {op} {b.c})',a.pre+b.pre,a.owned+b.owned)
        return a

def generate_general(functions, executable, wrappers=''):
    lines=['/* Generated Aevrix C11. Runtime must be included. */','#include "av_runtime.h"']
    lines += [wrappers]
    lines += [f.signature+';' for f in functions]
    for f in functions:
        lines += [f.signature+' {']+['    '+x for x in f.body]+['}']
    if executable:
        main=next((f for f in functions if f.name=='main'),None)
        if not main or main.params or main.result not in ('u64','void'):
            raise CompileError('standalone program requires fn main() -> u64 or void')
        lines += ['int main(int argc, char **argv) {','    av_init(argc, argv);']
        lines += ['    avg_main();','    return 0;'] if main.result=='void' else ['    uint64_t result = avg_main();','    return result <= 255 ? (int)result : 255;']
        lines += ['}']
    return '\n'.join(lines)+'\n'

def attach_kernels(parser, paths, threads=1, relaxed=False):
    from .compiler import Parser, generate
    kernels=[]
    for project in paths: kernels.extend(Parser(tokens=project.tokens).parse())
    if not kernels: return '', ''
    seen=set(); wrappers=[]
    for k in kernels:
        if k.name in seen or k.name in RESERVED: raise CompileError(f'conflicting kernel name {k.name}')
        seen.add(k.name)
        params=[]; call=[]; decl=[]
        for i,(_,ty,vec) in enumerate(k.params):
            if vec and ty=='bool': raise CompileError('bool arrays not supported in general program kernel calls')
            t=ty+'s' if vec else ty
            params.append(t); decl.append(f'{TYPES[t]} a{i}')
            call.extend([f'a{i}.data',f'a{i}.len'] if vec else [f'a{i}'])
        name=f'avw_{k.name}'
        result=k.result
        if k.expr.vector:
            if result=='bool':raise CompileError('bool array result not supported in general programs')
            first=next(i for i,(_,_,vec) in enumerate(k.params) if vec)
            result+='s'
            lengths=' '.join(f'if (a{i}.len!=a{first}.len) av_fail("kernel argument mismatch");' for i,(_,_,vec) in enumerate(k.params) if vec and i!=first)
            init=f'{lengths} {TYPES[result]} result=av_array_{k.result}(a{first}.len);'
            call.extend(['result.data','result.len'])
        else:
            init=f'{TYPES[result]} result;';call.append('&result')
        parser.externs[k.name]=(tuple(params),result,name)
        wrappers.append(f'static {TYPES[result]} {name}({", ".join(decl) or "void"}) {{ {init} if (av_{k.name}({", ".join(call)}) != 0) av_fail("kernel argument mismatch"); return result; }}')
    return generate(kernels,threads,relaxed)[0], '\n'.join(wrappers)
