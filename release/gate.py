#!/usr/bin/env python3
"""Evaluate release evidence. No implicit promotion, no fabricated receipts."""
from pathlib import Path
import argparse, json, os, sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from integration.run import digest,CASES
PLATFORMS={'linux-x86_64','linux-arm64','darwin-x86_64','darwin-arm64','win32-x86_64','win32-arm64'}
VERSION='1.0.0'
MIN_TESTS=208
def host_name(platform):
    return platform.replace('darwin-','macos-').replace('win32-','windows-')
def read_receipts(folder):
    for p in sorted(Path(folder).rglob('*.json')):
        try:
            value=json.loads(p.read_text(encoding='utf-8'))
            if isinstance(value,dict): yield p,value
        except (OSError,ValueError,UnicodeError): continue
def evaluate(receipts,identity,review=None,run_id=None,commit=None,package_pass=False):
    matching=[r for r in receipts if isinstance(r,dict) and r.get('source_sha256')==identity and r.get('version')==VERSION and (not run_id or r.get('ci_run_id')==run_id) and (not commit or r.get('ci_commit')==commit)]
    platforms={}
    for plat in PLATFORMS:
        passed=any(r.get('platform')==plat and r.get('compiler_host')==host_name(plat) and r.get('core')=='passed' and r.get('documentation')=='passed' and r.get('benchmarks')=='passed' and r.get('benchmark_backend')=='llvm' and r.get('skipped_tests')==0 and type(r.get('test_count')) is int and r['test_count']>=MIN_TESTS for r in matching)
        platforms[plat]='passed' if passed else 'missing_or_failed'
    connectors={}
    for c in CASES:
        passed=any(isinstance(r.get('connectors'),dict) and isinstance(r['connectors'].get(c),dict) and r['connectors'][c].get('status')=='passed' for r in matching)
        connectors[c]='passed' if passed else 'missing_or_failed'
    # Sanitizer receipts must be a successful Linux x86_64 platform qualification.
    sanitizers={}
    for key in ('address_undefined','leak'):
        sanitizers[key]='passed' if any(r.get('platform')=='linux-x86_64' and platforms['linux-x86_64']=='passed' and r.get('core')=='passed' and r.get('sanitizers',{}).get(key)=='passed' for r in matching if isinstance(r.get('sanitizers'),dict)) else 'missing_or_failed'
    # Signed provenance is not inferred from arbitrary local JSON. In CI, job success,
    # same workflow run & commit and artifacts retrieved by the workflow constrain provenance.
    docker='passed' if any(r.get('docker')=='passed' and r.get('ai_chat')=='passed' and r.get('ai_embeddings')=='passed' for r in matching) else 'missing_or_failed'
    approved=isinstance(review,dict) and review.get('source_sha256')==identity and review.get('version')==VERSION and isinstance(review.get('reviewer'),str) and bool(review['reviewer'].strip()) and all(review.get(k) is True for k in ('security_review','performance_review','release_review')) and (not commit or review.get('ci_commit')==commit)
    blockers=[f'target {p}: {v}' for p,v in sorted(platforms.items()) if v!='passed']
    blockers += [f'connector {c}: {v}' for c,v in sorted(connectors.items()) if v!='passed']
    blockers += [f'sanitizer {k}: {v}' for k,v in sanitizers.items() if v!='passed']
    if docker!='passed':blockers.append('Docker build/runtime and live local model chat/embeddings missing')
    if not package_pass:blockers.append('source package verification missing')
    if not approved:blockers.append('human review/approval of this source digest missing')
    return {'version':VERSION,'source_sha256':identity,'production_gate':'approved' if not blockers else 'blocked','platforms':platforms,'connectors':connectors,'sanitizers':sanitizers,'docker_and_live_ai':docker,'source_package':'passed' if package_pass else 'missing_or_failed','review':'approved' if approved else 'missing_or_failed','blockers':blockers}
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--evidence-dir',type=Path,required=True);p.add_argument('--review',type=Path);p.add_argument('--report',type=Path,default=ROOT/'build/ga-gate.json');p.add_argument('--run-id');p.add_argument('--commit');p.add_argument('--verified-package',action='store_true',help='only set by release packager after archive verification');args=p.parse_args()
    review=None
    if args.review:
        try:review=json.loads(args.review.read_text())
        except (OSError,ValueError):pass
    report=evaluate([r for _,r in read_receipts(args.evidence_dir)],digest(),review,args.run_id,args.commit,args.verified_package)
    args.report.parent.mkdir(parents=True,exist_ok=True);args.report.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2));return int(report['production_gate']!='approved')
if __name__=='__main__':raise SystemExit(main())
