"""Bounded, deterministic local import resolution for a single source project."""
from dataclasses import dataclass
import json
from pathlib import Path
from .compiler import CompileError,Token,lex,MAX_SOURCE,MAX_TOKENS
MAX_FILES=128
MAX_DEPTH=32
@dataclass(frozen=True)
class Project:
    tokens:list
    files:tuple
    kind:str
def general_tokens(ts,start=0,entry=True):
    """Lower entry-only top-level statements to the normal typed main."""
    i=start
    while ts[i].value=='fn':
        while ts[i].value not in ('{','<eof>'): i+=1
        if ts[i].value!='{': raise CompileError('expected function body')
        i+=1;depth=1
        while depth:
            v=ts[i].value
            if v=='<eof>': raise CompileError('unclosed function body')
            if v=='{': depth+=1
            elif v=='}': depth-=1
            i+=1
    out=list(ts[start:i])
    if ts[i].value!='<eof>':
        if not entry: raise CompileError(f'{ts[i].source}:{ts[i].line}: imported modules must contain only function declarations')
        t=ts[i]
        out.extend(Token(v,t.line,t.col,t.source) for v in ('fn','main','(',')','->','void','{'))
        out.extend(ts[i:-1]);last=ts[-1];out.append(Token('}',last.line,last.col,last.source))
    if len(out)>MAX_TOKENS: raise CompileError('total project token limit exceeded')
    return out

def load_project(entry):
    entry=Path(entry).resolve()
    root=entry.parent
    active=[];seen=set();ordered=[];body=[];kinds=set();total=0
    def visit(path):
        nonlocal total
        p=path.resolve()
        if p!=root and root not in p.parents:raise CompileError('import escapes project root: '+str(path))
        if p in active:raise CompileError('import cycle: '+' -> '.join(x.relative_to(root).as_posix() for x in active+[p]))
        if p in seen:return
        if len(active)>=MAX_DEPTH or len(seen)>=MAX_FILES:raise CompileError('import graph exceeds resource limit')
        if p.suffix!='.aev' or not p.is_file():raise CompileError('expected an existing .aev module: '+str(p))
        size=p.stat().st_size
        if size>MAX_SOURCE or total+size>MAX_SOURCE:raise CompileError('total project source exceeds 2 MiB')
        total+=size;seen.add(p);active.append(p)
        label=p.relative_to(root).as_posix()
        try:ts=lex(p.read_text(encoding='utf-8'),label)
        except (UnicodeError,OSError) as exc:raise CompileError(f'{label}: could not read module: {exc}') from exc
        i=0
        while ts[i].value=='import':
            tok=ts[i]
            if i+2>=len(ts) or not ts[i+1].value.startswith('"'):
                raise CompileError(f'{label}:{tok.line}:{tok.col}: expected import "relative.aev";')
            try:name=json.loads(ts[i+1].value)
            except ValueError as exc:raise CompileError(f'{label}:{tok.line}:{tok.col}: invalid import string') from exc
            rel=Path(name)
            if not name or rel.is_absolute() or rel.drive or '\x00' in name or '\\' in name or ':' in name or rel.suffix!='.aev':
                raise CompileError(f'{label}:{tok.line}:{tok.col}: import must be a relative .aev path using /')
            semi=ts[i+2].value==';'
            if not (semi or ts[i+2].value=='<eof>' or ts[i+2].line>ts[i+1].line):
                raise CompileError(f'{label}:{ts[i+2].line}: expected newline or semicolon after import')
            visit(p.parent/rel);i+=3 if semi else 2
        if ts[i].value!='<eof>':
            kind='kernel' if ts[i].value=='kernel' else 'fn'
            kinds.add(kind)
            body.extend(ts[i:-1] if kind=='kernel' else general_tokens(ts,i,p==entry))
            if len(body)>MAX_TOKENS:raise CompileError('total project token limit exceeded')
        ordered.append(p);active.pop()
    visit(entry)
    if len(kinds)!=1:raise CompileError('project must contain one declaration kind: fn or kernel')
    eof=Token('<eof>',1,1,entry.name)
    return Project(body+[eof],tuple(ordered),next(iter(kinds)))
