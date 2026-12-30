#!/usr/bin/env python3
"""Aevrix release qualification. Never equate local success with production GA."""
import argparse,datetime,json,os,platform,re,subprocess,sys,tempfile
from pathlib import Path
from integration.run import digest,CASES
ROOT=Path(__file__).resolve().parent
from compiler_cmd import compiler_command
REQUIRED_PLATFORMS={'linux-x86_64','linux-arm64','darwin-x86_64','darwin-arm64','win32-x86_64','win32-arm64'}
def platform_id():
    machine=platform.machine().lower();machine={'amd64':'x86_64','aarch64':'arm64'}.get(machine,machine)
    return sys.platform+'-'+machine
def run(args,env=None,timeout=300):
    return subprocess.run(args,cwd=ROOT,env=env,capture_output=True,text=True,timeout=timeout)
def write(path,data):path.parent.mkdir(parents=True,exist_ok=True);path.write_text(json.dumps(data,indent=2)+'\n')
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--report',type=Path,default=ROOT/'build/qualification.json')
    p.add_argument('--benchmark',action='store_true');p.add_argument('--portable-benchmark',action='store_true',help='benchmark with portable flags');p.add_argument('--rows',type=int,default=2_000_000)
    p.add_argument('--skip-sanitizers',action='store_true');p.add_argument('--leak-check',action='store_true',help='enable LeakSanitizer when supported')
    p.add_argument('--production',action='store_true',help='require complete cross-platform, connector and review evidence')
    p.add_argument('--evidence-dir',type=Path,help='directory of receipts from actual target runs')
    p.add_argument('--review',type=Path,help='human release/security review receipt for this source digest')
    args=p.parse_args()
    args.report=args.report.resolve();args.report.parent.mkdir(parents=True,exist_ok=True)
    identity=digest()
    evidence={'version':'1.0.0','source_sha256':identity,'platform':platform_id(),'recorded_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'core':'not_run','documentation':'not_run','sanitizers':{'address_undefined':'not_run','leak':'not_run'},'benchmarks':'not_run'}
    evidence['ci_run_id']=os.environ.get('GITHUB_RUN_ID','')
    evidence['ci_commit']=os.environ.get('GITHUB_SHA','')
    print('Aevrix release qualification:',evidence['platform'],flush=True)
    host=run([*compiler_command(),'--host']).stdout.strip()
    expected=platform_id().replace('darwin-','macos-').replace('win32-','windows-')
    evidence['compiler_host']=host
    import hashlib
    evidence['compiler_sha256']=hashlib.sha256(Path(compiler_command()[0]).read_bytes()).hexdigest()
    if host!=expected:
        raise SystemExit(f'Native compiler target mismatch: {host}, expected {expected}')
    t=run([sys.executable,'test.py'],timeout=900)
    log=t.stdout+t.stderr;(args.report.parent/'qualification-tests.log').write_text(log)
    print(log,flush=True)
    evidence['core']='passed' if t.returncode==0 else 'failed'
    evidence['documentation']='passed' if 'Documentation verified:' in log and t.returncode==0 else 'failed'
    n=re.search(r'Ran (\d+) tests',log);evidence['test_count']=int(n.group(1)) if n else 0
    skipped=re.search(r'skipped=(\d+)',log);evidence['skipped_tests']=int(skipped.group(1)) if skipped else 0
    if not args.skip_sanitizers:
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
            (args.report.parent/'qualification-sanitizers.log').write_text(sanlog)
    if args.benchmark or args.portable_benchmark:
        m=run([sys.executable,'bench/run.py','--rows',str(args.rows),'--rounds','11','--json',str(args.report.parent/'qualification-benchmarks.json')]+(['--portable'] if args.portable_benchmark else []),timeout=900)
        (args.report.parent/'qualification-benchmarks.log').write_text(m.stdout+m.stderr)
        evidence['benchmarks']='passed' if m.returncode==0 else 'failed'
    # Evidence is deliberately fail-closed and bound to the code/test digest.
    # These are unsigned receipts: validate their provenance before release.
    receipts=[evidence]
    if args.evidence_dir:
        for path in sorted(args.evidence_dir.rglob('*.json')):
            try:
                r=json.loads(path.read_text())
                if isinstance(r,dict) and r.get('source_sha256')==identity:receipts.append(r)
            except (OSError,ValueError):pass
    platforms={r.get('platform') for r in receipts if r.get('core')=='passed' and r.get('documentation')=='passed' and r.get('benchmarks')=='passed' and r.get('test_count',0)>=88 and r.get('skipped_tests')==0 and r.get('compiler_host')==r.get('platform','').replace('darwin-','macos-').replace('win32-','windows-')}
    connectors=set()
    for r in receipts:
        for name,detail in r.get('connectors',{}).items():
            if isinstance(detail,dict) and detail.get('status')=='passed':connectors.add(name)
    blockers=[]
    if evidence['core']!='passed' or evidence['documentation']!='passed' or evidence['skipped_tests']:blockers.append('local regression or documentation checks failed/skipped')
    for platform_name in sorted(REQUIRED_PLATFORMS-platforms):blockers.append('target qualification missing: '+platform_name)
    for driver in sorted(set(CASES)-connectors):blockers.append('live connector receipt missing: '+driver)
    if not any(r.get('sanitizers',{}).get('address_undefined')=='passed' for r in receipts):blockers.append('ASan/UBSan result missing')
    if not any(r.get('sanitizers',{}).get('leak')=='passed' for r in receipts):blockers.append('LeakSanitizer result missing')
    if not any(r.get('benchmarks')=='passed' for r in receipts):blockers.append('reproduced benchmark receipt missing')
    review_ok=False
    if args.review:
        try:
            review=json.loads(args.review.read_text())
            review_ok=review.get('source_sha256')==identity and bool(review.get('reviewer')) and all(review.get(k) is True for k in ('security_review','performance_review','release_review'))
        except (OSError,ValueError,TypeError):pass
    if not review_ok:blockers.append('human security, performance and release review missing')
    evidence['production_gate']='blocked' if blockers else 'evidence_complete_human_approval_required'
    evidence['blockers']=blockers
    write(args.report,evidence)
    print('\nProduction qualification:',evidence['production_gate'])
    for item in blockers:print(' - '+item)
    print('Evidence:',args.report)
    local_failed=evidence['core']!='passed' or evidence['documentation']!='passed' or evidence['sanitizers']['address_undefined']=='failed' or evidence['benchmarks']=='failed' or evidence['skipped_tests']!=0
    return int(local_failed or (args.production and bool(blockers)))
if __name__=='__main__':raise SystemExit(main())
