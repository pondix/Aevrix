#!/usr/bin/env python3
import math
import argparse,ctypes as c,json,os,platform,random,shlex,statistics,subprocess,sys,tempfile,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command
from native_library import NativeLibraries
from aevrix.compiler import native_flags
P=c.POINTER(c.c_uint64);U=c.c_uint64;N=c.c_size_t
def setup(lib,name,types):
    f=getattr(lib,name);f.argtypes=types;f.restype=c.c_int;return f
def measure(cases,rounds,expected=None,relaxed=False):
    rng=random.Random(822); results={name:[] for name in cases}
    for _,f in cases.items(): assert f()[0]==0
    values=[f()[1] for f in cases.values()]
    def equal(v,target):return math.isclose(v,target,rel_tol=1e-10,abs_tol=1e-10) if relaxed else v==target
    assert all(equal(v,values[0]) for v in values) and (expected is None or equal(values[0],expected)),values
    for _ in range(rounds):
        names=list(cases);rng.shuffle(names)
        for name in names:
            start=time.perf_counter_ns();status,v=cases[name]();elapsed=time.perf_counter_ns()-start
            assert status==0 and equal(v,values[0])
            results[name].append(elapsed/1e6)
    return {k:round(statistics.median(v),6) for k,v in results.items()},values[0]
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--rows',type=int,default=2_000_000);ap.add_argument('--rounds',type=int,default=11);ap.add_argument('--portable',action='store_true');ap.add_argument('--json',type=Path);args=ap.parse_args()
    if args.rows<=0 or args.rounds<3: ap.error('positive rows and >=3 rounds required')
    cc=os.environ.get('CC','gcc' if sys.platform=='win32' else 'cc'); native=not args.portable
    suffix='.dylib' if sys.platform=='darwin' else '.dll' if sys.platform=='win32' else '.so'
    with tempfile.TemporaryDirectory() as d, NativeLibraries() as libs:
        d=Path(d);av=d/('av'+suffix);par=d/('par'+suffix);base=d/('c'+suffix);rel=d/('rel'+suffix);relpar=d/('relpar'+suffix);cfast=d/('cfast'+suffix)
        cmd=[*compiler_command(),'build',str(ROOT/'examples/analytics.aev'),'-o',str(av),'--cc',cc]+(['--native'] if native else [])
        subprocess.run(cmd,check=True,stdout=subprocess.DEVNULL)
        parallel_cmd=cmd.copy();parallel_cmd[parallel_cmd.index('-o')+1]=str(par);parallel_cmd+=['--threads','4'];subprocess.run(parallel_cmd,check=True,stdout=subprocess.DEVNULL)
        subprocess.run(shlex.split(cc)+native_flags(native,threads=4)+['-dynamiclib' if sys.platform=='darwin' else '-shared']+(['-Wl,--export-all-symbols'] if sys.platform=='win32' else [])+[str(ROOT/'bench/baseline.c'),'-o',str(base)],check=True)
        for f,thread in ((rel,False),(relpar,True)):
            fast_cmd=cmd.copy();fast_cmd[fast_cmd.index('-o')+1]=str(f);fast_cmd+=['--fast-math']+(['--threads','4'] if thread else [])
            subprocess.run(fast_cmd,check=True,stdout=subprocess.DEVNULL)
        subprocess.run(shlex.split(cc)+native_flags(native,fast_math=True,threads=4)+['-dynamiclib' if sys.platform=='darwin' else '-shared']+(['-Wl,--export-all-symbols'] if sys.platform=='win32' else [])+[str(ROOT/'bench/baseline.c'),'-o',str(cfast)],check=True)
        aev=libs.load(av);parallel=libs.load(par);clib=libs.load(base);relaxed=libs.load(rel);relaxed_par=libs.load(relpar);fastc=libs.load(cfast)
        n=args.rows;a=(U*n)();b=(U*n)();r=(U*n)();scratch=(U*n)()
        clib.init_data.argtypes=[P,P,P,N];clib.init_data.restype=None;clib.init_data(a,b,r,n)
        out=U()
        def call(f,params):
            def run():
                rc=f(*params); return rc,out.value
            return run
        common=[P,N,P,N,P,N,U,P]; params=(a,n,b,n,r,n,3,c.byref(out))
        results={}
        revenue={
          'Aevrix':call(setup(aev,'av_filtered_revenue',common),params),
          'Aevrix 4 workers':call(setup(parallel,'av_filtered_revenue',common),params),
          'C 4 workers':call(setup(clib,'c_parallel4',common),params),
          'C hand-fused':call(setup(clib,'c_fused',common),params),
          'C materialized':call(setup(clib,'c_materialized',common+[P]),params+(scratch,)),
        }
        expected=sum(int(a[i])*int(b[i]) for i in range(n) if r[i]==3)&((1<<64)-1)
        med,value=measure(revenue,args.rounds,expected);results['filtered_revenue']={'median_ms':med,'checksum':value}
        common=[P,N,P];params=(a,n,c.byref(out))
        moments={
          'Aevrix':call(setup(aev,'av_moments',common),params),
          'Aevrix 4 workers':call(setup(parallel,'av_moments',common),params),
          'C 4 workers':call(setup(clib,'c_moments_parallel4',common),params),
          'C hand-fused':call(setup(clib,'c_moments_fused',common),params),
          'C separate':call(setup(clib,'c_moments_separate',common),params),
        }
        expected=sum(int(x)+int(x)*int(x) for x in a)&((1<<64)-1)
        med,value=measure(moments,args.rounds,expected);results['moments']={'median_ms':med,'checksum':value}
        mix={
          'Aevrix':call(setup(aev,'av_mix_hash',common),params),
          'Aevrix 4 workers':call(setup(parallel,'av_mix_hash',common),params),
          'C 4 workers':call(setup(clib,'c_mix_parallel4',common),params),
          'C hand-fused':call(setup(clib,'c_mix',common),params),
        }
        mask=(1<<64)-1
        def hashmix(x):
            z=((int(x)^(int(x)>>33))*18397679294719823053)&mask
            z=((z^(z>>33))*14181476777654086739)&mask
            return z^(z>>33)
        expected=sum(map(hashmix,a))&mask
        med,value=measure(mix,args.rounds,expected);results['integer_mix']={'median_ms':med,'checksum':value}
        # Independent f64 inputs and equally optimized C comparison.
        D=c.c_double;DP=c.POINTER(D);fa=(D*n)();fb=(D*n)();dout=D()
        clib.init_f64.argtypes=[DP,DP,N];clib.init_f64.restype=None;clib.init_f64(fa,fb,n)
        common=[DP,N,DP,N,DP];params=(fa,n,fb,n,c.byref(dout))
        def dcall(f):
            def run():
                rc=f(*params);return rc,dout.value
            return run
        strict={'Aevrix strict':dcall(setup(aev,'av_dot',common)),'C strict':dcall(setup(clib,'c_dot',common))}
        expected=0.0
        for i in range(n):expected+=fa[i]*fb[i]
        med,value=measure(strict,args.rounds,expected);results['dot_strict']={'median_ms':med,'checksum':value}
        relaxed_cases={
            'Aevrix relaxed':dcall(setup(relaxed,'av_dot',common)),
            'Aevrix relaxed 4 workers':dcall(setup(relaxed_par,'av_dot',common)),
            'C relaxed':dcall(setup(fastc,'c_dot',common)),
            'C relaxed 4 workers':dcall(setup(fastc,'c_dot_parallel4',common)),
        }
        expected=math.fsum(fa[i]*fb[i] for i in range(n))
        med,value=measure(relaxed_cases,args.rounds,expected,relaxed=True);results['dot_relaxed']={'median_ms':med,'checksum':value,'relative_tolerance':1e-10}
        # Fused array map: every output is compared with independent Python arithmetic
        # before timing; sampled outputs are checked on each randomized timing round.
        maplibs=[]
        for workers in (1,4):
            path=d/(f'map{workers}'+suffix)
            command=[*compiler_command(),'build',str(ROOT/'examples/maps.aev'),'-o',str(path),'--cc',cc,'--threads',str(workers)]+(['--native'] if native else [])
            subprocess.run(command,check=True,stdout=subprocess.DEVNULL)
            maplibs.append(libs.load(path))
        common=[P,N,P,N,P,N];params=(a,n,b,n,scratch,n)
        funcs={
            'Aevrix':(setup(maplibs[0],'av_mix',common),params),
            'Aevrix 4 workers':(setup(maplibs[1],'av_mix',common),params),
            'C hand-fused':(setup(clib,'c_map',common),params),
            'C 4 workers':(setup(clib,'c_map_parallel4',common),params),
            'C materialized':(setup(clib,'c_map_twopass',common+[P]),params+(r,)),
        }
        def mapcall(f,args):
            def run():
                rc=f(*args);return rc,(scratch[0],scratch[n//2],scratch[n-1])
            return run
        cases={name:mapcall(f,params) for name,(f,params) in funcs.items()}
        for name,f in cases.items():
            assert f()[0]==0,name
            assert all(scratch[i]==((a[i]^b[i])*3)&mask for i in range(n)),name
        expected=tuple(((a[i]^b[i])*3)&mask for i in (0,n//2,n-1))
        med,value=measure(cases,args.rounds,expected)
        results['array_map']={'median_ms':med,'checksum':list(value),'correctness':'all output elements verified before timing; three sampled elements checked per timed call'}
        report={'cpu_arch' :platform.machine(),'os':platform.platform(),'compiler':subprocess.check_output(shlex.split(cc)+['--version'],text=True).splitlines()[0],'flags':native_flags(native,threads=4),'rows':n,'rounds':args.rounds,'results':results,'relaxed_flags':native_flags(native,fast_math=True,threads=4),'note':'Synthetic data; randomized order, median wall-clock; matching native backend flags within each workload; non-fused or single-thread C is not a language ceiling.'}
        print(json.dumps(report,indent=2))
        if args.json:
            args.json.parent.mkdir(parents=True,exist_ok=True)
            args.json.write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
