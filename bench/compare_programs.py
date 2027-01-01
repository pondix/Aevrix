#!/usr/bin/env python3
"""Compare reviewed standalone Aevrix programs with paired, checked executions."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import random
import statistics
import subprocess
import sys
import tempfile
import time

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command

MAX_OUTPUT=1024*1024

def integer(value,lo,hi,label):
    if type(value) is not int or not lo<=value<=hi:
        raise ValueError(f'{label} must be an integer in {lo}..{hi}')
    return value

def load_cases(path):
    if path is None:
        return [{'name':'default','args':[],'stdin':'','exit':0}]
    if path.stat().st_size>256*1024:
        raise ValueError('case file exceeds 256 KiB')
    cases=json.loads(path.read_text(encoding='utf-8'))
    if not isinstance(cases,list) or not 1<=len(cases)<=32:
        raise ValueError('cases must be a JSON array with 1..32 objects')
    normalized=[];names=set()
    for i,raw in enumerate(cases):
        if not isinstance(raw,dict) or set(raw)-{'name','args','stdin','exit','stdout','stderr'}:
            raise ValueError(f'case {i+1}: unknown or invalid fields')
        case={'name':f'case-{i+1}','args':[],'stdin':'','exit':0,**raw}
        name=case['name']
        if not isinstance(name,str) or not 1<=len(name)<=128 or not name.isprintable() or name in names:
            raise ValueError(f'case {i+1}: name must be printable and unique')
        names.add(name)
        args=case['args']
        if not isinstance(args,list) or len(args)>128 or any(not isinstance(s,str) or '\0' in s or len(s)>4096 for s in args):
            raise ValueError(f'{name}: invalid args')
        for field in ('stdin','stdout','stderr'):
            if field in case and (not isinstance(case[field],str) or len(case[field].encode('utf-8'))>MAX_OUTPUT):
                raise ValueError(f'{name}: invalid {field}')
        integer(case['exit'],0,255,'exit')
        normalized.append(case)
    return normalized

def run_one(exe,case,work,timeout):
    # This is deliberately not a sandbox. The user must review both programs.
    # Files avoid unbounded RAM from stdout/stderr; only up to 1 MiB is read.
    # A timeout bounds the direct child; trusted programs must not spawn
    # background children or produce unbounded output.
    with tempfile.TemporaryFile() as out,tempfile.TemporaryFile() as err:
        started=time.perf_counter_ns()
        try:
            proc=subprocess.run([str(exe),*case['args']],cwd=work,input=case['stdin'].encode('utf-8'),
                                stdout=out,stderr=err,timeout=timeout,check=False)
        except subprocess.TimeoutExpired as e:
            raise ValueError(f"{case['name']}: program exceeded timeout") from e
        elapsed=time.perf_counter_ns()-started
        if out.tell()>MAX_OUTPUT or err.tell()>MAX_OUTPUT:
            raise ValueError(f"{case['name']}: program output exceeded 1 MiB per stream")
        out.seek(0);err.seek(0)
        observed=(proc.returncode,out.read(MAX_OUTPUT+1),err.read(MAX_OUTPUT+1))
    if observed[0]!=case['exit']:
        raise ValueError(f"{case['name']}: unexpected exit status {observed[0]} (expected {case['exit']})")
    for field,index in [('stdout',1),('stderr',2)]:
        if field in case and observed[index]!=case[field].encode('utf-8'):
            raise ValueError(f"{case['name']}: {field} did not match expected bytes")
    return elapsed/1e6,observed

def compare(original,candidate,cases,rounds,timeout,seed=2027):
    compiler=compiler_command()
    if any(p.suffix!='.aev' or not p.is_file() for p in (original,candidate)):
        raise ValueError('provide two existing .aev entry files')
    rng=random.Random(seed)
    with tempfile.TemporaryDirectory(prefix='aevrix-compare-') as name:
        tmp=Path(name);exes={};work={}
        for label,source in [('original',original),('candidate',candidate)]:
            work[label]=tmp/label;work[label].mkdir()
            exe=work[label]/('program.exe' if sys.platform=='win32' else 'program')
            p=subprocess.run([*compiler,'build',str(source.resolve()),'-o',str(exe),'--release'],
                             cwd=work[label],capture_output=True,timeout=120)
            if p.returncode!=0:
                raise ValueError(f'{label} compilation failed: '+p.stderr.decode('utf-8','replace')[:4000])
            exes[label]=exe
        results=[]
        for case in cases:
            # Warm both, compare every timed execution against the exact
            # original warm-up result. Reject nondeterminism, not only mismatch.
            _,baseline=run_one(exes['original'],case,work['original'],timeout)
            _,warm=run_one(exes['candidate'],case,work['candidate'],timeout)
            if warm!=baseline:
                raise ValueError(f"{case['name']}: candidate stdout/stderr/exit differs from original")
            times={k:[] for k in exes}
            for _ in range(rounds):
                order=list(exes);rng.shuffle(order)
                for label in order:
                    elapsed,observed=run_one(exes[label],case,work[label],timeout)
                    if observed!=baseline:
                        raise ValueError(f"{case['name']}: {label} output changed during timing")
                    times[label].append(elapsed)
            med={k:statistics.median(v) for k,v in times.items()}
            results.append({'case':case['name'],'exit':baseline[0],
                            'stdout_sha256':hashlib.sha256(baseline[1]).hexdigest(),
                            'stderr_sha256':hashlib.sha256(baseline[2]).hexdigest(),
                            'median_ms':med,'speedup_original_over_candidate':med['original']/med['candidate'],
                            'sample_ms':times,'output_equivalent_for_tested_runs':True})
    return {'method':'paired process wall-clock including startup, standard --release build, one warmup per program per case; randomized within pairs',
            'platform':platform.platform(),'arch':platform.machine(),'rounds':rounds,'seed':seed,
            'source_sha256':{'original_entry':hashlib.sha256(original.read_bytes()).hexdigest(),
                             'candidate_entry':hashlib.sha256(candidate.read_bytes()).hexdigest()},
            'results':results,'note':'Equivalent observed outputs for supplied cases only; not a proof of semantic equivalence, security, or general speed. No statistical significance claim.'}

def main(argv=None):
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('original',type=Path);p.add_argument('candidate',type=Path)
    p.add_argument('--trust-code',action='store_true',help='explicitly authorize executing both reviewed programs on this computer (not sandboxed)')
    p.add_argument('--cases',type=Path,help='JSON array of test cases (args, stdin, exit, expected stdout/stderr)')
    p.add_argument('--rounds',type=int,default=11);p.add_argument('--timeout',type=int,default=10)
    p.add_argument('--json',type=Path,help='write report to a new file, never overwrite')
    args=p.parse_args(argv)
    if not args.trust_code:p.error('--trust-code is required: review both programs before execution')
    try:
        integer(args.rounds,3,101,'rounds');integer(args.timeout,1,120,'timeout')
        if args.json and (args.json.exists() or args.json.is_symlink() or not args.json.parent.is_dir()):
            raise ValueError('report must be a new file in an existing directory')
        result=compare(args.original,args.candidate,load_cases(args.cases),args.rounds,args.timeout)
        data=json.dumps(result,indent=2,ensure_ascii=True)+'\n'
        if args.json:
            with args.json.open('x',encoding='utf-8') as f:f.write(data)
        print(data,end='')
        return 0
    except (ValueError,OSError,subprocess.SubprocessError) as e:
        print(f'Comparison failed: {e}',file=sys.stderr);return 1
if __name__=='__main__':raise SystemExit(main())
