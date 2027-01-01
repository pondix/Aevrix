#!/usr/bin/env python3
"""Aevrix release qualification. Never equate local success with production GA."""
import argparse,datetime,json,os,platform,re,subprocess,sys,tempfile,time,threading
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
def write(path,data):path.parent.mkdir(parents=True,exist_ok=True);path.write_text(json.dumps(data,indent=2)+'\n')
def local_failed(evidence):
    return (evidence['core']!='passed' or evidence['documentation']!='passed'
            or evidence['test_count']<MIN_TESTS or evidence['skipped_tests']!=0
            or evidence['sanitizers']['address_undefined']=='failed'
            or evidence['sanitizers']['leak']=='failed' or evidence['benchmarks']=='failed')
def local_summary(evidence):
    status='FAILED' if local_failed(evidence) else ('PARTIAL' if evidence['benchmarks']!='passed' or evidence['sanitizers']['address_undefined']!='passed' or evidence['sanitizers']['leak']=='skipped' else 'PASSED')
    return ('Local qualification: '+status+' ('+evidence['platform']+')\n'
            +f"  Regression tests: {evidence['test_count']} run, {evidence['skipped_tests']} skipped — {evidence['core']}\n"
            +f"  Documentation: {evidence['documentation']}\n"
            +f"  ASan/UBSan: {evidence['sanitizers']['address_undefined']}\n"
            +f"  LeakSanitizer: {evidence['sanitizers']['leak']}\n"
            +f"  C comparison benchmarks: {evidence['benchmarks']}")
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--report',type=Path,default=ROOT/'build/qualification.json')
    p.add_argument('--benchmark-backend',choices=['c','llvm'],default='llvm',help='backend used in the six C comparison workloads');p.add_argument('--benchmark',action='store_true',default=True,help='run C comparisons (default)');p.add_argument('--skip-benchmark',dest='benchmark',action='store_false',help='omit benchmarks for a partial local check');p.add_argument('--portable-benchmark',action='store_true',help='benchmark with portable flags');p.add_argument('--rows',type=int,default=2_000_000)
    p.add_argument('--skip-sanitizers',action='store_true');p.add_argument('--leak-check',action='store_true',default=None,help='require LeakSanitizer');p.add_argument('--skip-leak-check',dest='leak_check',action='store_false',help='explicitly omit leak detection')
    p.add_argument('--production',action='store_true',help='also assess readiness for official release packaging (all native targets, live integrations and review)')
    p.add_argument('--verbose',action='store_true',help='print full test logs')
    p.add_argument('--evidence-dir',type=Path,help='directory of receipts from actual target runs')
    p.add_argument('--review',type=Path,help='human release/security review receipt for this source digest')
    args=p.parse_args()
    if args.leak_check is None:args.leak_check=sys.platform.startswith('linux')
    if args.rows<=0:p.error('--rows must be positive')
    args.report=args.report.resolve();args.report.parent.mkdir(parents=True,exist_ok=True)
    identity=digest()
    evidence={'version':'1.0.0','source_sha256':identity,'platform':platform_id(),'recorded_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'core':'not_run','documentation':'not_run','sanitizers':{'address_undefined':'not_run','leak':'not_run'},'benchmarks':'not_run'}
    evidence['ci_run_id']=os.environ.get('GITHUB_RUN_ID','')
    evidence['ci_commit']=os.environ.get('GITHUB_SHA','')
    print('Aevrix local qualification:',evidence['platform'],flush=True)
    print('Running compiler, runtime and documentation checks…',flush=True)
    host=run([*compiler_command(),'--host']).stdout.strip()
    expected=platform_id().replace('darwin-','macos-').replace('win32-','windows-')
    evidence['compiler_host']=host
    import hashlib
    evidence['compiler_sha256']=hashlib.sha256(Path(compiler_command()[0]).read_bytes()).hexdigest()
    if host!=expected:
        raise SystemExit(f'Native compiler target mismatch: {host}, expected {expected}')
    t=run([sys.executable,'-u','test.py'],timeout=900,live=True)
    log=t.stdout+t.stderr;(args.report.parent/'qualification-tests.log').write_text(log)
    if t.returncode!=0:print('Regression failure; see qualification-tests.log',flush=True)
    evidence['core']='passed' if t.returncode==0 else 'failed'
    evidence['documentation']='passed' if 'Documentation verified:' in log and t.returncode==0 else 'failed'
    n=re.search(r'Ran (\d+) tests',log);evidence['test_count']=int(n.group(1)) if n else 0
    skipped=re.search(r'skipped=(\d+)',log);evidence['skipped_tests']=int(skipped.group(1)) if skipped else 0
    if not args.skip_sanitizers:
        print('Running sanitizer checks…',flush=True)
        with tempfile.TemporaryDirectory() as d:
            exe=Path(d)/('sanitize.exe' if sys.platform=='win32' else 'sanitize')
            build=run([*compiler_command(),'build','tests/sanitize.aev','-o',str(exe),'--sanitize','--kernels','examples/maps.aev'],timeout=120)
            sanlog=build.stdout+build.stderr
            if build.returncode==0:
                env={**os.environ,'ASAN_OPTIONS':f'detect_leaks={1 if args.leak_check else 0}:abort_on_error=1','UBSAN_OPTIONS':'halt_on_error=1'}
                test=run([str(exe)],env=env,timeout=60);sanlog+=test.stdout+test.stderr
                passed=test.returncode==0 and test.stdout=='0\n0\n' and not test.stderr
            else:passed=False
            evidence['sanitizers']['address_undefined']='passed' if passed else 'failed'
            if args.leak_check:evidence['sanitizers']['leak']='passed' if passed else 'failed'
            else:evidence['sanitizers']['leak']='skipped' if sys.platform.startswith('linux') else 'unsupported_by_default_toolchain'
            (args.report.parent/'qualification-sanitizers.log').write_text(sanlog)
    if args.skip_sanitizers:
        evidence['sanitizers']={'address_undefined':'skipped','leak':'skipped'}
    if args.benchmark or args.portable_benchmark:
        print('Running six C-comparison benchmark workloads…',flush=True)
        m=run([sys.executable,'bench/run.py','--rows',str(args.rows),'--rounds','11','--backend',args.benchmark_backend,'--json',str(args.report.parent/'qualification-benchmarks.json')]+(['--portable'] if args.portable_benchmark else []),timeout=900,live=True)
        (args.report.parent/'qualification-benchmarks.log').write_text(m.stdout+m.stderr)
        evidence['benchmarks']='passed' if m.returncode==0 else 'failed';evidence['benchmark_backend']=args.benchmark_backend
        if m.returncode==0:
            report=json.loads((args.report.parent/'qualification-benchmarks.json').read_text())
            for workload,result in report['results'].items():
                print(f'  {workload}: {result["median_ms"]} (median ms)',flush=True)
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
