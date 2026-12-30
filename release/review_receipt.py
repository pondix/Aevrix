"""Record explicit reviewer attestation, bound to an exact source and commit."""
from pathlib import Path
import argparse,json,os,sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from integration.run import digest
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);args=p.parse_args()
identity=digest()
if not os.environ.get('REVIEWER','').strip() or os.environ.get('REVIEWED_SHA')!=identity or not os.environ.get('GITHUB_SHA'):
    raise SystemExit('Reviewed source digest, explicit reviewer, and commit must be supplied.')
args.output.parent.mkdir(exist_ok=True,parents=True)
args.output.write_text(json.dumps({'version':'1.0.0','source_sha256':identity,'reviewer':os.environ['REVIEWER'],'ci_commit':os.environ['GITHUB_SHA'],'security_review':True,'performance_review':True,'release_review':True},indent=2)+'\n')
