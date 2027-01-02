#!/usr/bin/env python3
"""Compare fully-written managed array allocation paths with trusted same-host compilers."""
import argparse
import hashlib
import json
import platform
import random
import statistics
import subprocess
import tempfile
from pathlib import Path

MASK=(1<<64)-1
ROOT=Path(__file__).resolve().parents[1]
PROGRAM='''
let n=parse_u64(arg(1))
let rounds=parse_u64(arg(2))
let a=array_u64(n)
let b=array_u64(n)
for i in 0..n { a[i]=i*17+3; b[i]=i*31+5 }
if true {
    let v=OPERATION
    for i in 0..n { assert(v[i]==REFERENCE) }
}
let start=monotonic_ns()
var check=0
for j in 0..rounds {
    let v=OPERATION
    check+=v[j%n]
}
let elapsed=monotonic_ns()-start
print(check)
print(elapsed)
'''
def run(cmd):
    return subprocess.run([str(x) for x in cmd],check=True,capture_output=True,text=True,timeout=180)
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--before',required=True,type=Path);p.add_argument('--after',required=True,type=Path)
    p.add_argument('--rows',type=int,default=8192);p.add_argument('--iterations',type=int,default=5000)
    p.add_argument('--rounds',type=int,default=11);p.add_argument('--json',type=Path,required=True)
    a=p.parse_args()
    if not 1<=a.rows<=1_000_000 or not 1<=a.iterations<=100_000 or not 3<=a.rounds<=100:p.error('rows 1..1000000, iterations 1..100000, rounds 3..100 required')
    compilers={'before':a.before.resolve(),'after':a.after.resolve()}
    if not all(x.is_file() for x in compilers.values()):p.error('both compiler executables must exist')
    rng=random.Random(822);report={'platform':platform.platform(),'rows':a.rows,'iterations':a.iterations,'rounds':a.rounds,'compiler_sha256':{k:sha(v) for k,v in compilers.items()},'results':{}}
    with tempfile.TemporaryDirectory() as name:
        d=Path(name)
        for label,operation,reference,fn,flags in (
            ('array_clone','clone(a)','a[i]',lambda i:i*17+3,[]),
            ('managed_kernel_map','mix(a,b)','(a[i]^b[i])*3',lambda i:((i*17+3)^(i*31+5))*3,['--backend','llvm','--kernels',ROOT/'examples/maps.aev']),
        ):
            f=d/(label+'.aev');f.write_text(PROGRAM.replace('OPERATION',operation).replace('REFERENCE',reference))
            expected=sum(fn(j%a.rows) for j in range(a.iterations))&MASK
            exes={}
            for key,compiler in compilers.items():
                exe=d/(label+'-'+key+('.exe' if platform.system()=='Windows' else ''))
                run([compiler,'build',f,'-o',exe,'--release','--threads','1',*flags]);exes[key]=exe
            def measured(key):
                values=run([exes[key],a.rows,a.iterations]).stdout.splitlines()
                if len(values)!=2 or int(values[0])!=expected or int(values[1])<=0:raise RuntimeError(f'{label} {key}: invalid result or elapsed time')
                return int(values[1])/1e6
            for key in exes:measured(key)
            samples={key:[] for key in exes}
            for _ in range(a.rounds):
                order=list(exes);rng.shuffle(order)
                for key in order:samples[key].append(measured(key))
            before=statistics.median(samples['before']);after=statistics.median(samples['after'])
            ratios=[x/y for x,y in zip(samples['before'],samples['after'])]
            q1,_,q3=statistics.quantiles(ratios,n=4,method='inclusive')
            report['results'][label]={'before_ms':before,'after_ms':after,'median_speedup':before/after,'paired_median_speedup':statistics.median(ratios),'paired_q1':q1,'paired_q3':q3,'checksum':expected,'samples_ms':samples}
            print(f'{label}: {before:.3f} ms -> {after:.3f} ms; {before/after:.3f}x',flush=True)
    a.json.parent.mkdir(parents=True,exist_ok=True)
    a.json.write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
