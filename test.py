#!/usr/bin/env python3
"""One-command release sanity check and optional benchmark."""
import argparse,subprocess,sys,os
from pathlib import Path
ROOT=Path(__file__).resolve().parent
from compiler_cmd import compiler_command
def run(args): subprocess.run(args,cwd=ROOT,check=True,env={**os.environ,"PYTHONUTF8":"1"})
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--benchmark',action='store_true');p.add_argument('--rows',type=int,default=5_000_000)
    args=p.parse_args()
    run([*compiler_command(),'--version'])
    run([sys.executable,'-m','unittest','discover','-s','tests','-v'])
    run([sys.executable,'documentation_check.py'])
    if args.benchmark:
        (ROOT/'build').mkdir(exist_ok=True)
        run([sys.executable,'bench/run.py','--rows',str(args.rows),'--json','build/benchmark.json'])
    print('Aevrix checks passed')
if __name__=='__main__':main()
