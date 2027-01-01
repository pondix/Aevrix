#!/usr/bin/env python3
"""One-command release sanity check and optional benchmark."""
import argparse,subprocess,sys,os,re,time,concurrent.futures,threading
from pathlib import Path
ROOT=Path(__file__).resolve().parent
from compiler_cmd import compiler_command
def run(args): subprocess.run(args,cwd=ROOT,check=True,env={**os.environ,"PYTHONUTF8":"1"})
def regressions(jobs,env):
    # Each module is a separate interpreter: class fixtures and environment
    # changes stay local. Keep documentation and all timed benchmarks outside
    # the pool. Future nested suites use ordinary unittest discovery.
    tests=ROOT/'tests'
    modules=sorted(tests.glob('test*.py'))
    if jobs==1 or not modules or any(p.parent!=tests for p in tests.rglob('test*.py')):
        subprocess.run([sys.executable,'-m','unittest','discover','-s','tests','-v'],
                       cwd=ROOT,env=env,check=True)
        return
    lock=threading.Lock()
    def module(path):
        start=time.monotonic();lines=[]
        with subprocess.Popen([sys.executable,'-u','-m','unittest','discover','-s','tests','-p',path.name,'-v'],
                              cwd=ROOT,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                              text=True,errors='replace') as proc:
            for line in proc.stdout:
                lines.append(line)
                with lock:print(f'[{path.stem}] {line}',end='',flush=True)
            rc=proc.wait()
        log=''.join(lines)
        ran=re.findall(r'^Ran (\d+) tests? in ',log,re.M)
        skipped=re.findall(r'skipped=(\d+)',log)
        count=int(ran[-1]) if ran else 0
        with lock:print(f'[{path.stem}] finished in {time.monotonic()-start:.1f}s (exit {rc})',flush=True)
        return count,int(skipped[-1]) if skipped else 0,rc!=0 or not count
    with concurrent.futures.ThreadPoolExecutor(max_workers=min(jobs,len(modules))) as pool:
        results=list(pool.map(module,modules))
    count=sum(x[0] for x in results);skipped=sum(x[1] for x in results)
    print(f'Ran {count} tests',flush=True)
    print(f'Aggregate: skipped={skipped}',flush=True)
    if any(x[2] for x in results):raise SystemExit(1)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--benchmark',action='store_true');p.add_argument('--rows',type=int,default=5_000_000)
    p.add_argument('--jobs',type=int,default=min(2,os.cpu_count() or 1),help='isolated regression modules to run concurrently (1 = sequential)')
    args=p.parse_args()
    if not 1<=args.jobs<=8:p.error('--jobs must be 1..8')
    compiler=compiler_command()
    env={**os.environ,'AEVRIX_COMPILER':compiler[0],'PYTHONUTF8':'1','PYTHONUNBUFFERED':'1'}
    run([*compiler,'--version'])
    regressions(args.jobs,env)
    subprocess.run([sys.executable,'documentation_check.py'],cwd=ROOT,env=env,check=True)
    if args.benchmark:
        (ROOT/'build').mkdir(exist_ok=True)
        run([sys.executable,'bench/run.py','--rows',str(args.rows),'--json','build/benchmark.json'])
    print('Aevrix checks passed')
if __name__=='__main__':main()
