#!/usr/bin/env python3
"""Compare two actual native Aevrix compilers, same host, sources, flags and checksums."""
import argparse,hashlib,json,os,platform,random,statistics,subprocess,tempfile,time
from pathlib import Path
MASK=(1<<64)-1
WORKLOADS={
'unsigned_arithmetic': '''fn main()->void{
 let n=parse_u64(arg(1));var acc=0;var state=1234567;
 let start=monotonic_ns();
 for(i in range(0,n)){state=state*6364136223846793005+1;acc=acc+(state%97)+(state/31);}
 let elapsed=monotonic_ns()-start;print(acc);print(elapsed);
}''',
'function_calls': '''fn step(x:u64)->u64{return (x^(x>>13))*6364136223846793005+1;}
fn main()->void{
 let n=parse_u64(arg(1));var state=1234567;let start=monotonic_ns();
 for(i in range(0,n)){state=step(state);}
 let elapsed=monotonic_ns()-start;print(state);print(elapsed);
}''',
'bit_operations': '''fn main()->void{
 let n=parse_u64(arg(1));var state=1234567;var acc=0;let start=monotonic_ns();
 for(i in range(0,n)){state=state*6364136223846793005+1;acc=acc+bit_count(state)+bit_clz(state)+bit_ctz(state);}
 let elapsed=monotonic_ns()-start;print(acc);print(elapsed);
}''',
'owned_return': '''fn create(x:u64)->u64s { return [x,x+1,x+2]; }
fn main()->void{
 let n=parse_u64(arg(1));var acc=0;
 let start=monotonic_ns();
 for(i in range(n)){let a=create(i);acc+=a[0]+a[2];}
 let elapsed=monotonic_ns()-start;print(acc);print(elapsed);
}''',
'owned_record': '''struct Item { value:u64, text:str }
fn make(x:u64)->Item { return Item(x,to_str(x)); }
fn main()->void {
 let n=parse_u64(arg(1));var acc=0;let start=monotonic_ns();
 for(i in range(n)){var item=make(i);item.text=to_str(i+1);acc+=item.value+len(item.text);}
 let elapsed=monotonic_ns()-start;print(acc);print(elapsed);
}''',
'indexed_scan': '''fn main()->void{
 let n=parse_u64(arg(1));let a=array_u64(n);var state=1234567;
 for i in 0..len(a) {state=state*6364136223846793005+1;a[i]=state}
 var checksum=0;let start=monotonic_ns()
 for i in 0..len(a) {a[i]=(a[i]^(a[i]>>17))*3;checksum+=a[i]}
 let elapsed=monotonic_ns()-start;print(checksum);print(elapsed);
}''',
'repeated_text': '''fn main()->void{
 let n=parse_u64(arg(1));let start=monotonic_ns();
 let text=str_repeat("Aevrix!",n);let elapsed=monotonic_ns()-start;
 assert(len(text)==7*n && str_replace(text,"Aevrix!","")=="");
 print(len(text));print(elapsed);
}''',
'u64_sort': '''fn main()->void{
 let n=parse_u64(arg(1));let a=array_u64(n);var state=1234567;
 for(i in range(0,n)){state=state*6364136223846793005+1;a[i]=state;}
 let start=monotonic_ns();sort_u64(a);let elapsed=monotonic_ns()-start;
 var checksum=0;var prev=0;
 for(i in range(0,n)){if(a[i]<prev){print("invalid sort");return;}prev=a[i];checksum=checksum*31+a[i];}
 print(checksum);print(elapsed);
}'''}
# Same sources, flags, and outputs with the baseline and candidate.
WORKLOADS['u64_sort_byte']=WORKLOADS['u64_sort'].replace('a[i]=state;', 'a[i]=18446744073709551615-((state%256)*256);')
WORKLOADS['single_byte_repeat']=WORKLOADS['repeated_text'].replace('"Aevrix!"','"x"').replace('7*n','n')
WORKLOADS['single_byte_replace']= """fn main()->void{
 let n=parse_u64(arg(1));let text=str_repeat("ab",n);
 let start=monotonic_ns();let result=str_replace(text,"a","z");let elapsed=monotonic_ns()-start;
 assert(result==str_repeat("zb",n));
 print(len(result));print(elapsed);
}"""
def run(cmd):return subprocess.run([str(x) for x in cmd],check=True,capture_output=True,text=True,timeout=180)
def median(xs):return round(statistics.median(xs),6)
def metric(samples):
    a=median(samples['before']);b=median(samples['after'])
    ratios=[x/y for x,y in zip(samples['before'],samples['after'])]
    return {'before_ms':a,'after_ms':b,'speedup':round(a/b,3),'paired_median_speedup':statistics.median(ratios),'paired_q1_q3':statistics.quantiles(ratios,n=4,method='inclusive')[::2],'samples':samples}
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--before',required=True,type=Path);p.add_argument('--after',required=True,type=Path)
    p.add_argument('--iterations',type=int,default=5_000_000);p.add_argument('--sort-rows',type=int,default=500_000);p.add_argument('--rounds',type=int,default=9);p.add_argument('--json',type=Path,required=True)
    p.add_argument('--only',nargs='+',choices=list(WORKLOADS),help='time only the named runtime workloads; omit for full runtime and build suite')
    a=p.parse_args();assert a.rounds>=3 and a.iterations>0 and a.sort_rows>0
    compilers={'before':a.before.resolve(),'after':a.after.resolve()}
    rng=random.Random(1933);results={}
    with tempfile.TemporaryDirectory() as td:
        d=Path(td);suffix='.exe' if os.name=='nt' else ''
        for name,src in WORKLOADS.items():
            if a.only and name not in a.only:continue
            f=d/(name+'.aev');f.write_text(src);exes={};n=a.sort_rows if name.startswith('u64_sort') else a.iterations
            for key,compiler in compilers.items():
                exe=d/(name+'-'+key+suffix);run([compiler,'build',f,'-o',exe,'--release']);exes[key]=exe
            outputs={k:run([e,n]).stdout.split() for k,e in exes.items()}
            assert all(len(out)==2 and out[0].isdigit() and out[1].isdigit() for out in outputs.values()),outputs
            assert outputs['before'][0]==outputs['after'][0],outputs
            samples={k:[] for k in exes}
            for _ in range(a.rounds):
                order=list(exes);rng.shuffle(order)
                for key in order:
                    out=run([exes[key],n]).stdout.split()
                    assert out[0]==outputs['before'][0],out
                    samples[key].append(int(out[1])/1e6)
            results[name]={**metric(samples),'items':n,'checksum':outputs['before'][0]}
            print(name,results[name]['speedup'],flush=True)
        for label,src in ({'hello_build':'fn main()->void{print("hello");}','numerical_build':WORKLOADS['unsigned_arithmetic']} if not a.only else {}).items():
            f=d/(label+'.aev');f.write_text(src);samples={k:[] for k in compilers};sizes={}
            for _ in range(max(3,a.rounds//2)):
                order=list(compilers);rng.shuffle(order)
                for key in order:
                    exe=d/(label+'-'+key+suffix);start=time.perf_counter_ns()
                    run([compilers[key],'build',f,'-o',exe,'--release'])
                    samples[key].append((time.perf_counter_ns()-start)/1e6);sizes[key]=exe.stat().st_size
            results[label]={**metric(samples),'binary_bytes':sizes};print(label,results[label]['speedup'],flush=True)
    report={'platform':platform.platform(),'machine':platform.machine(),'compiler':run([os.environ.get('CC','cc'),'--version']).stdout.splitlines()[0] if os.name!='nt' else 'native backend on Windows','compiler_sha256':{k:hashlib.sha256(v.read_bytes()).hexdigest() for k,v in compilers.items()},'rounds':a.rounds,'results':results,'note':'Same compiler backend and --release flags; seeded randomized timing order; medians; equality checked. Runtime timers exclude setup, output and process startup. Sort checks every element order and rolling checksum. Build timing includes full native build. No claim about other languages or platforms.'}
    a.json.parent.mkdir(parents=True,exist_ok=True);a.json.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:{'before_ms':v['before_ms'],'after_ms':v['after_ms'],'speedup':v['speedup']} for k,v in results.items()},indent=2))
if __name__=='__main__':main()
