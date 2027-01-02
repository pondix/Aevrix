#!/usr/bin/env python3
import math
import hashlib
from array import array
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
def paired_comparison(samples,candidate,baseline):
    # Every sample index belongs to the same randomized round. Report the
    # interquartile range as dispersion, not as a confidence interval.
    current=samples[candidate];reference=samples[baseline]
    if len(current)!=len(reference) or len(current)<3 or min(current+reference)<=0:
        raise ValueError('paired comparison requires >=3 positive matched samples')
    ratios=[b/a for a,b in zip(current,reference)]
    q1,_,q3=statistics.quantiles(ratios,n=4,method='inclusive')
    return {'candidate':candidate,'baseline':baseline,
            'median_ratio':statistics.median(reference)/statistics.median(current),
            'paired_median_speedup':statistics.median(ratios),
            'paired_q1':q1,'paired_q3':q3,'rounds':len(ratios)}

def summarize_samples(samples):
    medians={k:round(statistics.median(v),6) for k,v in samples.items()}
    def best(prefix):
        return min((k for k in samples if k.startswith(prefix) and not (prefix=='Aevrix' and k.startswith('Aevrix C backend'))),
                   key=lambda k:statistics.median(samples[k]),default=None)
    candidate=best('Aevrix');comparisons={}
    if candidate:
        for key,prefix in (('vs_c','C '),('vs_previous','Previous Aevrix')):
            baseline=best(prefix)
            if baseline:comparisons[key]=paired_comparison(samples,candidate,baseline)
    # Compare identical serial/parallel/math variants as well as fastest ones.
    matched={}
    for name in samples:
        if name.startswith('Aevrix') and not name.startswith('Aevrix C backend'):
            previous='Previous '+name
            if previous in samples:matched[name]=paired_comparison(samples,name,previous)
    return {'median_ms':medians,'samples_ms':samples,'comparisons':comparisons,
            'matched_previous':matched}

def measure(cases,rounds,expected=None,relaxed=False):
    rng=random.Random(822); results={name:[] for name in cases}
    def equal(v,target):return math.isclose(v,target,rel_tol=1e-10,abs_tol=1e-10) if relaxed else v==target
    first=None
    for name,f in cases.items():
        status,value=f()
        if status!=0:raise RuntimeError(f'{name}: warm-up returned {status}')
        status,value=f()
        if first is None:first=value
        if status!=0 or not equal(value,first) or (expected is not None and not equal(value,expected)):
            raise RuntimeError(f'{name}: output mismatch during warm-up')
    for _ in range(rounds):
        names=list(cases);rng.shuffle(names)
        for name in names:
            start=time.perf_counter_ns();status,v=cases[name]();elapsed=time.perf_counter_ns()-start
            if status!=0 or not equal(v,first) or (expected is not None and not equal(v,expected)):
                raise RuntimeError(f'{name}: timed output mismatch')
            results[name].append(elapsed/1e6)
    return {**summarize_samples(results),'checksum':first}
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--rows',type=int,default=2_000_000);ap.add_argument('--workers',type=int,default=4,help='same worker cap for previous/current Aevrix and C (2..32)');ap.add_argument('--rounds',type=int,default=11);ap.add_argument('--portable',action='store_true');ap.add_argument('--json',type=Path);ap.add_argument('--before-compiler',type=Path,help='optional previous native compiler for same-round comparison');ap.add_argument('--before-backend',choices=['c','llvm'],default='c',help='backend used by --before-compiler');ap.add_argument('--backend',choices=['c','llvm'],default='c');ap.add_argument('--compare-backends',action='store_true',help='time the current C backend alongside the LLVM backend in identical rounds');ap.add_argument('--llvm-vector-width',choices=['auto','1','2','4','8'],default='auto');ap.add_argument('--llvm-unroll',choices=['auto','1','2','4','8'],default='auto');ap.add_argument('--llvm-cc');ap.add_argument('--c-min-rows',type=int,default=None,help='C parallel threshold; default matches Aevrix full-cap threshold');ap.add_argument('--quiet',action='store_true',help='write JSON to --json and print only progress');args=ap.parse_args()
    if args.c_min_rows is None: args.c_min_rows=args.workers*(65536 if sys.platform in ('darwin','win32') else 262144)
    if not 1<=args.c_min_rows<=2147483647: ap.error('--c-min-rows must be 1..2147483647')
    if args.quiet and not args.json:ap.error('--quiet requires --json')
    if args.rows<=0 or args.rounds<3 or not 2<=args.workers<=32: ap.error('positive rows, >=3 rounds and 2..32 workers required')
    if args.before_backend!='c' and not args.before_compiler:ap.error('--before-backend requires --before-compiler')
    if args.compare_backends and (args.backend!='llvm' or args.before_compiler):ap.error('--compare-backends requires --backend llvm and cannot be combined with --before-compiler')
    if args.backend!='llvm' and (args.llvm_vector_width!='auto' or args.llvm_unroll!='auto' or args.llvm_cc):ap.error('LLVM options require --backend llvm')
    if args.before_compiler and not args.before_compiler.is_file():ap.error('--before-compiler must name an existing native compiler executable')
    cc=os.environ.get('CC','gcc' if sys.platform=='win32' else 'cc'); native=not args.portable
    active=['--backend',args.backend]
    if args.backend=='llvm':
        active+=['--llvm-vector-width',args.llvm_vector_width,'--llvm-unroll',args.llvm_unroll]
        if args.llvm_cc:active+=['--llvm-cc',args.llvm_cc]
    prev_command=([str(args.before_compiler.resolve())] if args.before_compiler else compiler_command() if args.compare_backends else None)
    comparison='Aevrix C backend' if args.compare_backends else 'Previous Aevrix'
    previous_flags=['--backend','llvm']+(['--llvm-cc',args.llvm_cc] if args.llvm_cc else []) if args.before_backend=='llvm' else []

    suffix='.dylib' if sys.platform=='darwin' else '.dll' if sys.platform=='win32' else '.so'
    def progress(message):
        if args.quiet:print(message,flush=True)
    progress('Building current and C benchmark libraries'+(' and previous compiler variants' if prev_command else '')+'…')
    with tempfile.TemporaryDirectory() as d, NativeLibraries() as libs:
        d=Path(d);av=d/('av'+suffix);par=d/('par'+suffix);base=d/('c'+suffix);rel=d/('rel'+suffix);relpar=d/('relpar'+suffix);cfast=d/('cfast'+suffix)
        cmd=[*compiler_command(),'build',str(ROOT/'examples/analytics.aev'),'-o',str(av),'--cc',cc]+active+(['--native'] if native else [])
        subprocess.run(cmd,check=True,stdout=subprocess.DEVNULL)
        parallel_cmd=cmd.copy();parallel_cmd[parallel_cmd.index('-o')+1]=str(par);parallel_cmd+=['--threads',str(args.workers)];subprocess.run(parallel_cmd,check=True,stdout=subprocess.DEVNULL)
        subprocess.run(shlex.split(cc)+native_flags(native,threads=args.workers)+[f'-DBENCH_WORKERS={args.workers}',f'-DBENCH_MIN_ROWS={args.c_min_rows}']+['-dynamiclib' if sys.platform=='darwin' else '-shared']+(['-Wl,--export-all-symbols'] if sys.platform=='win32' else [])+[str(ROOT/'bench/baseline.c'),'-o',str(base)],check=True)
        for f,thread in ((rel,False),(relpar,True)):
            fast_cmd=cmd.copy();fast_cmd[fast_cmd.index('-o')+1]=str(f);fast_cmd+=['--fast-math']+(['--threads',str(args.workers)] if thread else [])
            subprocess.run(fast_cmd,check=True,stdout=subprocess.DEVNULL)
        subprocess.run(shlex.split(cc)+native_flags(native,fast_math=True,threads=args.workers)+[f'-DBENCH_WORKERS={args.workers}',f'-DBENCH_MIN_ROWS={args.c_min_rows}']+['-dynamiclib' if sys.platform=='darwin' else '-shared']+(['-Wl,--export-all-symbols'] if sys.platform=='win32' else [])+[str(ROOT/'bench/baseline.c'),'-o',str(cfast)],check=True)
        reuse=d/('creuse'+suffix);reusefast=d/('creusefast'+suffix)
        for target,fast in ((reuse,False),(reusefast,True)):
            subprocess.run(shlex.split(cc)+native_flags(native,fast_math=fast,threads=args.workers)+[f'-DBENCH_WORKERS={args.workers}',f'-DBENCH_MIN_ROWS={args.c_min_rows}']+['-DAEVRIX_BENCH_REUSE','-dynamiclib' if sys.platform=='darwin' else '-shared']+(['-Wl,--export-all-symbols'] if sys.platform=='win32' else [])+[str(ROOT/'bench/baseline.c'),'-o',str(target)],check=True)
        recycled=libs.load(reuse);recycled_fast=libs.load(reusefast)
        aev=libs.load(av);parallel=libs.load(par);clib=libs.load(base);relaxed=libs.load(rel);relaxed_par=libs.load(relpar);fastc=libs.load(cfast)
        previous={}
        if prev_command:
            old=prev_command
            for key,workers,fast in (('serial',1,False),('parallel',args.workers,False),('relaxed',1,True),('relaxed_parallel',args.workers,True)):
                path=d/('old_'+key+suffix)
                build=[*old,'build',str(ROOT/'examples/analytics.aev'),'-o',str(path),'--cc',cc,'--threads',str(workers)]
                subprocess.run(build+previous_flags+(['--native'] if native else [])+(['--fast-math'] if fast else []),check=True,stdout=subprocess.DEVNULL)
                previous[key]=libs.load(path)
        def add_previous(cases,symbol,signature,params):
            if previous:
                cases[comparison]=call(setup(previous['serial'],symbol,signature),params)
                cases[comparison+f' {args.workers} workers']=call(setup(previous['parallel'],symbol,signature),params)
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
          f'Aevrix {args.workers} workers':call(setup(parallel,'av_filtered_revenue',common),params),
          f'C {args.workers} workers':call(setup(clib,'c_parallel4',common),params),
          f'C reused {args.workers} workers':call(setup(recycled,'c_parallel4',common),params),
          'C hand-fused':call(setup(clib,'c_fused',common),params),
          'C materialized':call(setup(clib,'c_materialized',common+[P]),params+(scratch,)),
        }
        expected=sum(int(a[i])*int(b[i]) for i in range(n) if r[i]==3)&((1<<64)-1)
        add_previous(revenue,'av_filtered_revenue',common,params)
        results['filtered_revenue']=measure(revenue,args.rounds,expected)
        progress('  filtered_revenue: verified and timed')
        common=[P,N,P];params=(a,n,c.byref(out))
        moments={
          'Aevrix':call(setup(aev,'av_moments',common),params),
          f'Aevrix {args.workers} workers':call(setup(parallel,'av_moments',common),params),
          f'C {args.workers} workers':call(setup(clib,'c_moments_parallel4',common),params),
          f'C reused {args.workers} workers':call(setup(recycled,'c_moments_parallel4',common),params),
          'C hand-fused':call(setup(clib,'c_moments_fused',common),params),
          'C separate':call(setup(clib,'c_moments_separate',common),params),
        }
        expected=sum(int(x)+int(x)*int(x) for x in a)&((1<<64)-1)
        add_previous(moments,'av_moments',common,params)
        results['moments']=measure(moments,args.rounds,expected)
        progress('  moments: verified and timed')
        mix={
          'Aevrix':call(setup(aev,'av_mix_hash',common),params),
          f'Aevrix {args.workers} workers':call(setup(parallel,'av_mix_hash',common),params),
          f'C {args.workers} workers':call(setup(clib,'c_mix_parallel4',common),params),
          f'C reused {args.workers} workers':call(setup(recycled,'c_mix_parallel4',common),params),
          'C hand-fused':call(setup(clib,'c_mix',common),params),
        }
        mask=(1<<64)-1
        def hashmix(x):
            z=((int(x)^(int(x)>>33))*18397679294719823053)&mask
            z=((z^(z>>33))*14181476777654086739)&mask
            return z^(z>>33)
        expected=sum(map(hashmix,a))&mask
        add_previous(mix,'av_mix_hash',common,params)
        results['integer_mix']=measure(mix,args.rounds,expected)
        progress('  integer_mix: verified and timed')
        # Independent f64 inputs and equally optimized C comparison.
        D=c.c_double;DP=c.POINTER(D);fa=(D*n)();fb=(D*n)();dout=D()
        clib.init_f64.argtypes=[DP,DP,N];clib.init_f64.restype=None;clib.init_f64(fa,fb,n)
        common=[DP,N,DP,N,DP];params=(fa,n,fb,n,c.byref(dout))
        def dcall(f):
            def run():
                rc=f(*params);return rc,dout.value
            return run
        strict={'Aevrix strict':dcall(setup(aev,'av_dot',common)),'C strict':dcall(setup(clib,'c_dot',common))}
        if previous: strict[comparison+' strict']=dcall(setup(previous['serial'],'av_dot',common))
        expected=0.0
        for i in range(n):expected+=fa[i]*fb[i]
        results['dot_strict']=measure(strict,args.rounds,expected)
        progress('  dot_strict: verified and timed')
        relaxed_cases={
            'Aevrix relaxed':dcall(setup(relaxed,'av_dot',common)),
            f'Aevrix relaxed {args.workers} workers':dcall(setup(relaxed_par,'av_dot',common)),
            'C relaxed':dcall(setup(fastc,'c_dot',common)),
            f'C relaxed {args.workers} workers':dcall(setup(fastc,'c_dot_parallel4',common)),
            f'C relaxed reused {args.workers} workers':dcall(setup(recycled_fast,'c_dot_parallel4',common)),
        }
        if previous:
            relaxed_cases[comparison+' relaxed']=dcall(setup(previous['relaxed'],'av_dot',common))
            relaxed_cases[comparison+f' relaxed {args.workers} workers']=dcall(setup(previous['relaxed_parallel'],'av_dot',common))
        expected=math.fsum(fa[i]*fb[i] for i in range(n))
        results['dot_relaxed']={**measure(relaxed_cases,args.rounds,expected,relaxed=True),'relative_tolerance':1e-10}
        progress('  dot_relaxed: verified and timed')
        # Fused array map: every output is compared with independent Python arithmetic
        # before timing; sampled outputs are checked on each randomized timing round.
        maplibs=[]
        for workers in (1,args.workers):
            path=d/(f'map{workers}'+suffix)
            command=[*compiler_command(),'build',str(ROOT/'examples/maps.aev'),'-o',str(path),'--cc',cc,'--threads',str(workers)]+active+(['--native'] if native else [])
            subprocess.run(command,check=True,stdout=subprocess.DEVNULL)
            maplibs.append(libs.load(path))
        common=[P,N,P,N,P,N];params=(a,n,b,n,scratch,n)
        funcs={
            'Aevrix':(setup(maplibs[0],'av_mix',common),params),
            f'Aevrix {args.workers} workers':(setup(maplibs[1],'av_mix',common),params),
            'C hand-fused':(setup(clib,'c_map',common),params),
            f'C {args.workers} workers':(setup(clib,'c_map_parallel4',common),params),
            f'C reused {args.workers} workers':(setup(recycled,'c_map_parallel4',common),params),
            'C materialized':(setup(clib,'c_map_twopass',common+[P]),params+(r,)),
        }
        if previous:
            for workers in (1,args.workers):
                path=d/(f'oldmap{workers}'+suffix)
                command=[*prev_command,'build',str(ROOT/'examples/maps.aev'),'-o',str(path),'--cc',cc,'--threads',str(workers)]+previous_flags+(['--native'] if native else [])
                subprocess.run(command,check=True,stdout=subprocess.DEVNULL)
                oldlib=libs.load(path)
                funcs[comparison+(f' {args.workers} workers' if workers==args.workers else '')]=(setup(oldlib,'av_mix',common),params)
        def mapcall(f,args):
            def run():
                rc=f(*args);return rc,(scratch[0],scratch[n//2],scratch[n-1])
            return run
        cases={name:mapcall(f,params) for name,(f,params) in funcs.items()}
        # Calculate the independent reference once, then compare every byte
        # of every implementation's output. Avoid repeating millions of
        # Python integer expressions for each candidate.
        reference=array('Q',(((a[i]^b[i])*3)&mask for i in range(n)))
        if reference.itemsize!=c.sizeof(U):raise RuntimeError('u64 reference width mismatch')
        expected_bytes=reference.tobytes()
        for name,f in cases.items():
            status,_=f()
            if status!=0 or bytes(scratch)!=expected_bytes:
                raise RuntimeError(f'{name}: full map output mismatch')
        expected=tuple(reference[i] for i in (0,n//2,n-1))
        results['array_map']={**measure(cases,args.rounds,expected),'checksum':list(expected),'correctness':'all output elements verified before timing; three sampled elements checked per timed call'}
        progress('  array_map: verified and timed')
        report={'cpu_arch' :platform.machine(),'os':platform.platform(),'compiler':subprocess.check_output(shlex.split(cc)+['--version'],text=True).splitlines()[0],'flags':native_flags(native,threads=args.workers)+[f'-DBENCH_WORKERS={args.workers}',f'-DBENCH_MIN_ROWS={args.c_min_rows}'],'rows':n,'rounds':args.rounds,'worker_limit':args.workers,'results':results,'relaxed_flags':native_flags(native,fast_math=True,threads=args.workers)+[f'-DBENCH_WORKERS={args.workers}',f'-DBENCH_MIN_ROWS={args.c_min_rows}'],'note':'Synthetic data; randomized order, median wall-clock; matching native backend flags within each workload; non-fused or single-thread C is not a language ceiling.'}
        report['c_min_rows']=args.c_min_rows
        report['parallel_comparison']='C uses the configured fixed worker count at or above the reported BENCH_MIN_ROWS threshold; regular C launches workers per call; C reused uses a persistent Linux worker group or native macOS/Windows OS pool. Aevrix revision 8 uses the reusable dispatch path. Warm-up calls precede randomized timing. Compare both C baselines; the faster is the stronger comparison.'
        report['aevrix_backend']=args.backend
        if args.backend=='llvm':
            report['llvm_vector_width']=args.llvm_vector_width;report['llvm_unroll']=args.llvm_unroll
            report['llvm_engine']=subprocess.check_output(shlex.split(args.llvm_cc)+['--version'],text=True).splitlines()[0] if args.llvm_cc else subprocess.check_output([*compiler_command(),'--llvm-info'],text=True).strip()
            if report['llvm_engine'].startswith('clang IR driver'):
                report['llvm_engine']=subprocess.check_output(['clang','--version'],text=True).splitlines()[0]
            report['note']='Synthetic data; randomized order, median wall-clock; C baseline uses the stated C compiler and flags; direct LLVM leaves use the stated LLVM engine and O3 pipeline. Distinct toolchains are disclosed. Non-fused or single-thread C is not a language ceiling.'
            report['flags_scope']='C baseline and C wrappers; direct LLVM IR carries its own integer and floating-point semantics'
        if args.compare_backends:report['comparison_backend']='c'
        if args.before_compiler:
            report['previous_compiler']=str(args.before_compiler.name);report['previous_backend']=args.before_backend
            report['previous_compiler_sha256']=hashlib.sha256(args.before_compiler.read_bytes()).hexdigest()
        if not args.quiet:print(json.dumps(report,indent=2))
        if args.json:
            args.json.parent.mkdir(parents=True,exist_ok=True)
            args.json.write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
