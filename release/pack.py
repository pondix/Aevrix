#!/usr/bin/env python3
"""Build a source-only Aevrix archive. Commercial website is managed separately."""
from pathlib import Path
import argparse,hashlib,json,shutil,sys,tempfile,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from release.gate import evaluate,read_receipts,PLATFORMS,VERSION
from integration.run import digest

def sha(data): return hashlib.sha256(data).hexdigest()

def manifest(root):
    p=root/'SHA256SUMS.txt'
    p.write_text(''.join(f'{sha(f.read_bytes())}  {f.relative_to(root).as_posix()}\n' for f in sorted(root.rglob('*')) if f.is_file() and f!=p),encoding='utf-8')

def zip_tree(root,dest,prefix=''):
    with zipfile.ZipFile(dest,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        for p in sorted(root.rglob('*')):
            if p.is_file(): z.write(p,prefix+p.relative_to(root).as_posix())
    with zipfile.ZipFile(dest) as z:
        if z.testzip() is not None: raise ValueError('Archive CRC verification failed')

def verify_package(source,prefix):
    with zipfile.ZipFile(source) as z:
        if z.testzip() is not None: raise ValueError('Corrupt archive')
        names=z.namelist()
        if len(set(names)) != len(names): raise ValueError('Duplicate archive files')
        expected=set()
        for line in z.read(prefix+'SHA256SUMS.txt').decode('utf-8').splitlines():
            checksum,rel=line.split('  ',1)
            if '/' in rel and rel.split('/')[0]=='website' or rel.startswith('release/site-template/'):
                raise ValueError('Unexpected website asset')
            p=prefix+rel
            if sha(z.read(p))!=checksum:raise ValueError(f'Checksum failed: {rel}')
            expected.add(p)
        if set(names)!=expected|{prefix+'SHA256SUMS.txt'}:raise ValueError('Unexpected archive contents')

def binary_receipts(receipts,identity,args):
    binaries={}
    for target in PLATFORMS:
        receipt=next((x for x in receipts if x.get('source_sha256')==identity and x.get('version')==VERSION and x.get('platform')==target and x.get('core')=='passed' and x.get('documentation')=='passed' and (not args.run_id or x.get('ci_run_id')==args.run_id) and (not args.commit or x.get('ci_commit')==args.commit)),None)
        if not receipt:continue
        filename='aevc.exe' if target.startswith('win32') else 'aevc'
        file=args.evidence_dir/('native-aevc-'+target)/filename
        if file.is_file() and sha(file.read_bytes())==receipt.get('compiler_sha256'):binaries[target]=file
        elif target=='linux-x86_64' and not args.promote and (ROOT/'bin/aevc').is_file() and sha((ROOT/'bin/aevc').read_bytes())==receipt.get('compiler_sha256'):binaries[target]=ROOT/'bin/aevc'
    return binaries

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--evidence-dir',type=Path,required=True);p.add_argument('--review',type=Path)
    p.add_argument('--run-id');p.add_argument('--commit');p.add_argument('--promote',action='store_true')
    p.add_argument('--output-dir',type=Path,default=ROOT/'dist');args=p.parse_args()
    args.evidence_dir=args.evidence_dir.resolve();args.output_dir=args.output_dir.resolve()
    identity=digest();receipts=[r for _,r in read_receipts(args.evidence_dir)]
    review=json.loads(args.review.read_text()) if args.review else None
    if args.promote and (not args.run_id or not args.commit or not review):raise SystemExit('Promotion requires same-run CI artifacts and explicit review.')
    binaries=binary_receipts(receipts,identity,args)
    # This gate predicts the package-verification result; no output is published
    # until the complete actual archive is checksummed and verified below.
    pre=evaluate(receipts,identity,review,args.run_id,args.commit,package_pass=True)
    if args.promote and (pre['production_gate']!='approved' or set(binaries)!=PLATFORMS):
        print(json.dumps(pre,indent=2));raise SystemExit('GA BLOCKED: missing evidence or matching native binary artifacts')
    label='1.0.0 GA' if args.promote else '1.0.0 GA candidate'
    artifact='Aevrix-1.0.0.zip' if args.promote else 'Aevrix-1.0.0-GA-Candidate.zip'
    with tempfile.TemporaryDirectory(prefix='aevrix-source-package-') as td:
        root=Path(td);src=root/'Aevrix-1.0.0'
        shutil.copytree(ROOT,src,ignore=shutil.ignore_patterns('build','bin','prebuilt','__pycache__','*.pyc','.git','dist','SHA256SUMS.txt','release-evidence','website','site-template'))
        (src/'prebuilt').mkdir()
        for target,path in binaries.items():
            dest=src/'prebuilt'/target/path.name;dest.parent.mkdir();shutil.copyfile(path,dest);dest.chmod(0o755)
        (src/'prebuilt/README.md').write_text('Native binaries correspond to attached receipts for this exact source. Other systems must bootstrap. An active bin/ is never shipped.\n')
        ev=src/'release-evidence';ev.mkdir()
        for i,x in enumerate(receipts):
            if x.get('source_sha256')==identity and x.get('version')==VERSION:
                (ev/f'receipt-{i:03}.json').write_text(json.dumps(x,indent=2)+'\n')
        if args.promote:(ev/'review.json').write_text(json.dumps(review,indent=2)+'\n')
        report=pre if args.promote else {**pre,'production_gate':'blocked','blockers':pre['blockers']+['explicit promotion not requested']}
        (ev/'ga-gate.json').write_text(json.dumps(report,indent=2)+'\n')
        (src/'RELEASE-STATUS.txt').write_text(label+'\n'+('Approved by the guarded workflow; see release-evidence/ga-gate.json.' if args.promote else 'NOT GA. Await real target evidence and human approval.')+'\n')
        manifest(src)
        source=root/artifact;prefix=src.name+'/'
        zip_tree(src,source,prefix)
        verify_package(source,prefix)
        final=evaluate(receipts,identity,review,args.run_id,args.commit,package_pass=True)
        if args.promote and final['production_gate']!='approved':raise SystemExit('GA BLOCKED')
        args.output_dir.mkdir(exist_ok=True,parents=True);out=args.output_dir/artifact
        shutil.copyfile(source,out)
        if sha(out.read_bytes())!=sha(source.read_bytes()):raise SystemExit('Archive copy checksum failed')
        print('Packaged and verified',out,sha(out.read_bytes()))
if __name__=='__main__':main()
