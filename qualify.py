#!/usr/bin/env python3
"""Aevrix release qualification. Never equate local success with production GA."""
import argparse,datetime,json,os,platform,re,subprocess,sys,tempfile,time,threading,shlex
from pathlib import Path
from integration.run import digest
from release.gate import evaluate, read_receipts, MIN_TESTS
ROOT=Path(__file__).resolve().parent
from compiler_cmd import compiler_command
def platform_id():
    machine=platform.machine().lower();machine={'amd64':'x86_64','aarch64':'arm64'}.get(machine,machine)
    return sys.platform+'-'+machine
def run(args,env=None,timeout=300,live=False):
    started=time.monotonic()
    if not live:
        return subprocess.run(args,cwd=ROOT,env=env,capture_output=True,text=True,timeout=timeout)
    lines=[]
    with subprocess.Popen(args,cwd=ROOT,env={**(os.environ if env is None else env),'PYTHONUNBUFFERED':'1'},
                          stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,errors='replace') as proc:
        def drain():
            for line in proc.stdout:
                lines.append(line)
                print(line,end='',flush=True)
        reader=threading.Thread(target=drain,daemon=True)
        reader.start()
        try:
            while proc.poll() is None:
                elapsed=time.monotonic()-started
                if elapsed>=timeout:
                    raise subprocess.TimeoutExpired(args,timeout)
                try:proc.wait(timeout=min(15,timeout-elapsed))
                except subprocess.TimeoutExpired:
                    print(f'  Still running ({time.monotonic()-started:.0f}s elapsed)',flush=True)
        finally:
            if proc.poll() is None:proc.kill()
            proc.wait()
            reader.join()
        print(f'  Finished in {time.monotonic()-started:.1f}s (exit {proc.returncode})',flush=True)
        return subprocess.CompletedProcess(args,proc.returncode,''.join(lines),'')
def leak_probe(directory):
    # Prove that the actual C sanitizer runtime detects a known leak before
    # claiming a clean fixture passed LeakSanitizer. Keep the ASan/UBSan
    # result independent of platform support and process-tracing restrictions.
    source=directory/'leak_probe.c'
    exe=directory/('leak_probe.exe' if sys.platform=='win32' else 'leak_probe')
    source.write_text('#include <stdlib.h>\nint main(void) { void *p=malloc(97); if(!p)return 2; ((volatile unsigned char*)p)[0]=42; p=0; return 0; }\n')
    cc=shlex.split(os.environ.get('CC') or ('gcc' if sys.platform=='win32' else 'cc'))
    build=run(cc+['-std=c11','-O0','-g','-fsanitize=address,undefined',str(source),'-o',str(exe)],timeout=120)
    log=build.stdout+build.stderr
    if build.returncode:return 'failed',log
    env={**os.environ,'ASAN_OPTIONS':'detect_leaks=1:abort_on_error=0','UBSAN_OPTIONS':'halt_on_error=1','LSAN_OPTIONS':'exitcode=23'}
    test=run([str(exe)],env=env,timeout=60)
    output=test.stdout+test.stderr;log+=output
    lower=output.lower()
    if 'leaksanitizer does not work under ptrace' in lower:return 'unsupported_environment',log
    if 'detect_leaks is not supported' in lower or 'leak detection is not supported' in lower:return 'unsupported_toolchain',log
    if test.returncode==23 and 'detected memory leaks' in lower and '97 byte' in lower:return 'available',log
    # A successful run without a report is not evidence that leak detection
    # works; never silently convert it into a pass.
    return ('unverified' if test.returncode==0 else 'failed'),log

def write(path,data):path.parent.mkdir(parents=True,exist_ok=True);path.write_text(json.dumps(data,indent=2)+'\n')
def local_failed(evidence):
    return (evidence['core']!='passed' or evidence['documentation']!='passed'
            or evidence['test_count']<MIN_TESTS or evidence['skipped_tests']!=0
            or evidence['sanitizers']['address_undefined']=='failed'
            or evidence['sanitizers']['leak']=='failed' or evidence['benchmarks']=='failed'
            or (evidence.get('leak_required',False) and evidence['sanitizers']['leak']!='passed'))
def local_summary(evidence):
    status='FAILED' if local_failed(evidence) else ('PARTIAL' if evidence['benchmarks']!='passed' or evidence['sanitizers']['address_undefined']!='passed' or evidence['sanitizers']['leak'] not in ('passed','unsupported_toolchain') else 'PASSED')
    return ('Local qualification: '+status+' ('+evidence['platform']+')\n'
            +f"  Regression tests: {evidence['test_count']} run, {evidence['skipped_tests']} skipped — {evidence['core']}\n"
            +f"  Documentation: {evidence['documentation']}\n"
            +f"  ASan/UBSan: {evidence['sanitizers']['address_undefined']}\n"
            +f"  LeakSanitizer: {evidence['sanitizers']['leak']}\n"
            +f"  C comparison benchmarks: {evidence['benchmarks']}")
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--report',type=Path,default=ROOT/'build/qualification.json')
    p.add_argument('--benchmark-backend',choices=['c','llvm'],default='llvm',help='backend used in the six C comparison workloads');p.add_argument('--benchmark',action='store_true',default=True,help='run C comparisons (default)');p.add_argument('--skip-benchmark',dest='benchmark',action='store_false',help='omit benchmarks for a partial local check');p.add_argument('--portable-benchmark',action='store_true',help='benchmark with portable flags');p.add_argument('--rows',type=int,default=2_000_000)
    p.add_argument('--benchmark-rounds',type=int,default=11,help='randomized timing rounds per workload (minimum 3)')
    p.add_argument('--before-compiler',type=Path,help='trusted previous native compiler for same-round comparison')
    p.add_argument('--before-backend',choices=['c','llvm'],default='llvm',help='backend of previous compiler (default llvm)')
    p.add_argument('--llvm-vector-width',choices=['auto','1','2','4','8'],default='auto',help='direct LLVM benchmark lane policy')
    p.add_argument('--llvm-unroll',choices=['auto','1','2','4','8'],default='auto',help='direct LLVM scalar reduction policy')
    p.add_argument('--benchmark-workers',type=int,default=4,help='benchmark worker cap (2..32)')
    p.add_argument('--skip-sanitizers',action='store_true');p.add_argument('--leak-check',action='store_true',default=None,help='require LeakSanitizer');p.add_argument('--skip-leak-check',dest='leak_check',action='store_false',help='explicitly omit leak detection')
    p.add_argument('--production',action='store_true',help='also assess readiness for official release packaging (all native targets, live integrations and review)')
    p.add_argument('--verbose',action='store_true',help='print full test logs')
    p.add_argument('--evidence-dir',type=Path,help='directory of receipts from actual target runs')
    p.add_argument('--review',type=Path,help='human release/security review receipt for this source digest')
    p.add_argument('--jobs',type=int,default=min(2,os.cpu_count() or 1),help='isolated regression modules to run concurrently (1 = sequential)')
    args=p.parse_args()
    if not 1<=args.jobs<=8:p.error('--jobs must be 1..8')
    if args.rows<=0:p.error('--rows must be positive')
    if args.benchmark_rounds<3:p.error('--benchmark-rounds must be at least 3')
    if args.before_compiler:
        args.before_compiler=args.before_compiler.resolve()
        if not args.before_compiler.is_file():p.error('--before-compiler must name an existing native compiler executable')
        if not (args.benchmark or args.portable_benchmark):p.error('--before-compiler requires benchmarks')
    if (args.llvm_vector_width!='auto' or args.llvm_unroll!='auto') and args.benchmark_backend!='llvm':p.error('LLVM tuning options require LLVM benchmarks')
    if not 2<=args.benchmark_workers<=32:p.error('--benchmark-workers must be 2..32')
    args.report=args.report.resolve();args.report.parent.mkdir(parents=True,exist_ok=True)
    identity=digest()
    evidence={'version':'1.0.0','source_sha256':identity,'platform':platform_id(),'recorded_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'core':'not_run','documentation':'not_run','sanitizers':{'address_undefined':'not_run','leak':'not_run'},'benchmarks':'not_run'}
    evidence['leak_required']=args.leak_check is True
    evidence['ci_run_id']=os.environ.get('GITHUB_RUN_ID','')
    evidence['ci_commit']=os.environ.get('GITHUB_SHA','')
    print('Aevrix local qualification:',evidence['platform'],flush=True)
    print('Running compiler, runtime and documentation checks…',flush=True)
    compiler=compiler_command()
    host=run([*compiler,'--host']).stdout.strip()
    expected=platform_id().replace('darwin-','macos-').replace('win32-','windows-')
    evidence['compiler_host']=host
    import hashlib
    evidence['compiler_sha256']=hashlib.sha256(Path(compiler[0]).read_bytes()).hexdigest()
    if host!=expected:
        raise SystemExit(f'Native compiler target mismatch: {host}, expected {expected}')
    if args.before_compiler:
        before_host=run([str(args.before_compiler),'--host'],timeout=10)
        if before_host.returncode!=0 or before_host.stdout.strip()!=host:
            p.error('previous compiler must be a working native executable for '+host)
        if hashlib.sha256(args.before_compiler.read_bytes()).hexdigest()==evidence['compiler_sha256']:
            p.error('previous and current compilers are identical; preserve the old compiler before rebuilding')
    validated_env={**os.environ,'AEVRIX_COMPILER':compiler[0]}
    t=run([sys.executable,'-u','test.py','--jobs',str(args.jobs)],env=validated_env,timeout=900,live=True)
    log=t.stdout+t.stderr;(args.report.parent/'qualification-tests.log').write_text(log)
    if t.returncode!=0:print('Regression failure; see qualification-tests.log',flush=True)
    evidence['core']='passed' if t.returncode==0 else 'failed'
    evidence['documentation']='passed' if 'Documentation verified:' in log and t.returncode==0 else 'failed'
    n=re.findall(r'^Ran (\d+) tests?',log,re.M);evidence['test_count']=int(n[-1]) if n else 0
    skipped=re.findall(r'^(?:Aggregate: skipped=|(?:OK|FAILED) \([^\n)]*?skipped=)(\d+)',log,re.M);evidence['skipped_tests']=int(skipped[-1]) if skipped else 0
    if not args.skip_sanitizers:
        print('Running ASan/UBSan checks…',flush=True)
        with tempfile.TemporaryDirectory() as d:
            directory=Path(d)
            exe=directory/('sanitize.exe' if sys.platform=='win32' else 'sanitize')
            build=run([*compiler,'build','tests/sanitize.aev','-o',str(exe),'--sanitize','--kernels','examples/maps.aev','--kernels','examples/composed_kernels.aev','--threads','6'],timeout=120)
            sanlog=build.stdout+build.stderr
            if build.returncode==0:
                env={**os.environ,'ASAN_OPTIONS':'detect_leaks=0:abort_on_error=1','UBSAN_OPTIONS':'halt_on_error=1'}
                test=run([str(exe)],env=env,timeout=60);sanlog+=test.stdout+test.stderr
                passed=test.returncode==0 and test.stdout=='0\n0\n' and not test.stderr
            else:passed=False
            evidence['sanitizers']['address_undefined']='passed' if passed else 'failed'
            if args.leak_check is False:
                evidence['sanitizers']['leak']='skipped'
            elif not passed:
                evidence['sanitizers']['leak']='not_run'
            else:
                print('Checking LeakSanitizer capability and runtime…',flush=True)
                probe_status,probe_log=leak_probe(directory)
                sanlog+=probe_log
                evidence['sanitizers']['leak']=probe_status
                if probe_status=='available':
                    leak_env={**env,'ASAN_OPTIONS':'detect_leaks=1:abort_on_error=1',
                              'LSAN_OPTIONS':'exitcode=23'}
                    test=run([str(exe)],env=leak_env,timeout=60)
                    sanlog+=test.stdout+test.stderr
                    evidence['sanitizers']['leak']='passed' if test.returncode==0 and test.stdout=='0\n0\n' and not test.stderr else 'failed'
                print('  LeakSanitizer: '+evidence['sanitizers']['leak'],flush=True)
            (args.report.parent/'qualification-sanitizers.log').write_text(sanlog)
    if args.skip_sanitizers:
        evidence['sanitizers']={'address_undefined':'skipped','leak':'skipped'}
    if args.benchmark or args.portable_benchmark:
        print('Running six C-comparison benchmark workloads…',flush=True)
        flags=['--portable'] if args.portable_benchmark else []
        if args.benchmark_backend=='llvm':flags+=['--llvm-vector-width',args.llvm_vector_width,'--llvm-unroll',args.llvm_unroll]
        if args.before_compiler:flags+=['--before-compiler',str(args.before_compiler),'--before-backend',args.before_backend]
        m=run([sys.executable,'bench/run.py','--rows',str(args.rows),'--rounds',str(args.benchmark_rounds),'--workers',str(args.benchmark_workers),'--backend',args.benchmark_backend,'--quiet','--json',str(args.report.parent/'qualification-benchmarks.json')]+flags,env=validated_env,timeout=900,live=True)
        (args.report.parent/'qualification-benchmarks.log').write_text(m.stdout+m.stderr)
        evidence['benchmarks']='passed' if m.returncode==0 else 'failed';evidence['benchmark_backend']=args.benchmark_backend
        if m.returncode==0:
            report=json.loads((args.report.parent/'qualification-benchmarks.json').read_text())
            evidence['performance']={}
            evidence['benchmark_rounds']=report['rounds']
            evidence['benchmark_workers']=report['worker_limit']
            if args.benchmark_backend=='llvm':evidence['benchmark_llvm_unroll']=report['llvm_unroll']
            if args.before_compiler:
                evidence['previous_compiler_sha256']=report['previous_compiler_sha256']
                evidence['previous_backend']=report['previous_backend']
            for workload,result in report['results'].items():
                times=result['median_ms'];comparison=result['comparisons']['vs_c']
                a=comparison['candidate'];c=comparison['baseline'];ratio=comparison['median_ratio']
                evidence['performance'][workload]={'aevrix_ms':times[a],'aevrix_variant':a,'c_ms':times[c],'c_variant':c,'speedup':ratio,'vs_c':comparison}
                print(f'  {workload}: Aevrix {times[a]:.6f} ms vs C {times[c]:.6f} ms ({ratio:.3f}x); paired {comparison["paired_median_speedup"]:.3f}x [Q1–Q3 {comparison["paired_q1"]:.3f}–{comparison["paired_q3"]:.3f}x]',flush=True)
                previous=result['comparisons'].get('vs_previous')
                if previous:
                    evidence['performance'][workload]['vs_previous']=previous
                    evidence['performance'][workload]['matched_previous']=result['matched_previous']
                    print(f'    vs previous: {previous["paired_median_speedup"]:.3f}x [Q1–Q3 {previous["paired_q1"]:.3f}–{previous["paired_q3"]:.3f}x]',flush=True)
    else:evidence['benchmarks']='skipped'
    # Global readiness is kept in a machine-readable receipt, separate from
    # local results. An exact-source bundled receipt can be combined with target
    # and integration evidence; the official packager enforces same-run CI provenance.
    receipts=[evidence]
    bundled=ROOT/'tests/qualification.json'
    if bundled.is_file():
        try:
            r=json.loads(bundled.read_text())
            if isinstance(r,dict) and r.get('source_sha256')==identity:receipts.append(r)
        except (OSError,ValueError):pass
    if args.evidence_dir:receipts.extend(r for _,r in read_receipts(args.evidence_dir))
    review=None
    if args.review:
        try:review=json.loads(args.review.read_text())
        except (OSError,ValueError):pass
    gate=evaluate(receipts,identity,review,package_pass=False)
    evidence['production_gate']=gate['production_gate']
    evidence['blockers']=gate['blockers']
    evidence['local_status']='failed' if local_failed(evidence) else ('partial' if 'PARTIAL' in local_summary(evidence).splitlines()[0] else 'passed')
    write(args.report,evidence)
    print('\n'+local_summary(evidence))
    print('Evidence:',args.report)
    if args.production:
        readiness=[item for item in gate['blockers'] if item!='source package verification missing']
        if readiness:
            print('\nRelease packaging readiness: requires additional evidence')
            for item in readiness:print(' - '+item)
        else:print('\nRelease evidence complete. Finish with the guarded release packager to verify the archive and approve GA.')
        return int(local_failed(evidence) or bool(readiness))
    return int(local_failed(evidence))
if __name__=='__main__':raise SystemExit(main())
