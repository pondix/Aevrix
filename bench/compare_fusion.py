#!/usr/bin/env python3
"""Measure equivalent managed pipelines, with and without kernel composition.

Setup and verification occur outside the timed interval. Both compilers build
materialized variants; only the new one can build the composed syntax.
"""
import argparse,hashlib,json,os,platform,random,statistics,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
MASK=(1<<64)-1
COMMON='''kernel revenue(price:u64[],quantity:u64[])->u64[] => price*quantity
kernel mask_region(value:u64[],region:u64[],wanted:u64)->u64[] => select(region==wanted,value,0)
kernel total_values(value:u64[])->u64 => sum(value)
'''
COMPOSED=COMMON+'''kernel region_revenue(price:u64[],quantity:u64[],region:u64[],wanted:u64)->u64 =>
sum(mask_region(revenue(price,quantity),region,wanted))
'''
PROGRAM='''let n=parse_u64(arg(1))
let iterations=parse_u64(arg(2))
let prices=array_u64(n)
let quantities=array_u64(n)
let regions=array_u64(n)
for i in 0..len(prices) {
    prices[i]=i*6364136223846793005+17
    quantities[i]=i%19+1
    regions[i]=i%8
}
var checksum=0
let start=monotonic_ns()
for i in 0..iterations {
    let wanted=i%8
    BODY
}
let elapsed=monotonic_ns()-start
print(checksum)
print(elapsed)
print(memory_peak())
'''
MATERIALIZED='''let values=revenue(prices,quantities)
    let masked=mask_region(values,regions,wanted)
    checksum+=total_values(masked)'''
FUSED='checksum+=region_revenue(prices,quantities,regions,wanted)'

def run(cmd):
    return subprocess.run([str(x) for x in cmd],check=True,capture_output=True,text=True,timeout=240)
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def quartiles(values):
    q=statistics.quantiles(values,n=4,method='inclusive')
    return [round(q[0],6),round(q[2],6)]
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--before',required=True,type=Path);p.add_argument('--after',type=Path,default=ROOT/'bin'/('aevc.exe' if os.name=='nt' else 'aevc'))
    p.add_argument('--rows',type=int,default=500_000);p.add_argument('--iterations',type=int,default=12)
    p.add_argument('--rounds',type=int,default=11);p.add_argument('--workers',type=int,default=4)
    p.add_argument('--backend',choices=['c','llvm'],default='llvm');p.add_argument('--native',action='store_true')
    p.add_argument('--json',type=Path,required=True)
    a=p.parse_args()
    if a.rows<1 or a.iterations<1 or a.rounds<3 or not 1<=a.workers<=32:p.error('positive rows and iterations, at least three rounds, 1..32 workers required')
    before,after=a.before.resolve(),a.after.resolve()
    if before==after or sha(before)==sha(after):p.error('preserve a distinct earlier compiler')
    if run([before,'--host']).stdout!=run([after,'--host']).stdout:p.error('compiler host mismatch')
    groups=[0]*8
    for i in range(a.rows):groups[i%8]=(groups[i%8]+((i*6364136223846793005+17)&MASK)*(i%19+1))&MASK
    expected=sum(groups[i%8] for i in range(a.iterations))&MASK
    variants={'before_materialized':(before,COMMON,MATERIALIZED),'after_materialized':(after,COMMON,MATERIALIZED),'after_composed':(after,COMPOSED,FUSED)}
    samples={name:[] for name in variants};peaks={name:[] for name in variants}
    with tempfile.TemporaryDirectory() as td:
        d=Path(td);executables={}
        for name,(compiler,kernel,body) in variants.items():
            src=d/(name+'.aev');src.write_text(PROGRAM.replace('BODY',body))
            kernels=d/(name+'-kernels.aev');kernels.write_text(kernel)
            exe=d/(name+('.exe' if os.name=='nt' else ''))
            flags=['--native'] if a.native else []
            run([compiler,'build',src,'--kernels',kernels,'--backend',a.backend,'--threads',a.workers,'--release','-o',exe,*flags])
            executables[name]=exe
        def execute(name,record):
            output=run([executables[name],a.rows,a.iterations]).stdout.split()
            if len(output)!=3 or not all(x.isdigit() for x in output):raise RuntimeError('invalid benchmark output: '+name)
            value,elapsed,peak=map(int,output)
            if value!=expected or elapsed<=0:raise RuntimeError('checksum or timer failure: '+name)
            if record:samples[name].append(elapsed/1e6);peaks[name].append(peak)
        for name in variants:execute(name,False)
        rng=random.Random(826)
        for _ in range(a.rounds):
            order=list(variants);rng.shuffle(order)
            for name in order:execute(name,True)
    baseline=samples['before_materialized'];materialized=samples['after_materialized'];composed=samples['after_composed']
    if max(peaks['after_composed'])>=min(peaks['after_materialized']):raise RuntimeError('composition did not reduce managed peak')
    ratios=[b/c for b,c in zip(baseline,composed)]
    paired=[b/c for b,c in zip(materialized,composed)]
    report={'platform':platform.platform(),'machine':platform.machine(),'before_sha256':sha(before),'after_sha256':sha(after),'backend':a.backend,'native':a.native,'rows':a.rows,'iterations':a.iterations,'workers':a.workers,'rounds':a.rounds,'checksum':expected,'results':{k:{'median_ms':round(statistics.median(samples[k]),6),'peak_managed_bytes':max(peaks[k]),'samples_ms':samples[k]} for k in variants},'paired_composed_vs_before':{'median':round(statistics.median(ratios),6),'q1_q3':quartiles(ratios)},'paired_composed_vs_after_materialized':{'median':round(statistics.median(paired),6),'q1_q3':quartiles(paired)},'note':'Same native host, row values, math contract, rounds and worker cap. No C comparison; the composed program uses a new kernel syntax. Peak includes setup and live managed arrays; allocator and dispatch costs are part of the timed pipeline.'}
    a.json.parent.mkdir(parents=True,exist_ok=True);a.json.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:{'median_ms':v['median_ms'],'peak_managed_bytes':v['peak_managed_bytes']} for k,v in report['results'].items()},indent=2))
    print('Paired composition vs before:',report['paired_composed_vs_before'])
    print('Paired composition vs current materialized:',report['paired_composed_vs_after_materialized'])

if __name__=='__main__':main()
