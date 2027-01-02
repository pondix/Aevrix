#!/usr/bin/env python3
"""Read-only live connector checks. Connections provided through environment only."""
import argparse,json,os,platform,subprocess,sys,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command
CASES={
    'postgres':('AEVRIX_IT_POSTGRES_DSN','SELECT $1::text'),
    'mysql':('AEVRIX_IT_MYSQL_DATABASE','SELECT ?'),
    'mariadb':('AEVRIX_IT_MARIADB_DATABASE','SELECT ?'),
    'sqlserver':('AEVRIX_IT_SQLSERVER_ODBC','SELECT ?'),
    'odbc':('AEVRIX_IT_GENERIC_ODBC','SELECT CAST(? AS VARCHAR(100))'),
    'oracle':('AEVRIX_IT_ORACLE_DSN','SELECT :1 FROM dual'),
    'clickhouse':('AEVRIX_IT_CLICKHOUSE_URL','SELECT {p:String}'),
    'mongodb':('AEVRIX_IT_MONGO_URI','{"ping":1}'),
    'redis':('AEVRIX_IT_REDIS_URL','["PING"]'),
}
PAYLOAD="Aevrix ' parameter ; -- no SQL"
def digest():
    import hashlib
    h=hashlib.sha256()
    for folder in ('aevrix','runtime','tests','bench','integration','web','native','release','docs'):
        for p in sorted((ROOT/folder).rglob('*')):
            if p.is_file() and p.suffix in ('.py','.c','.h','.cpp','.hpp','.aev') and '__pycache__' not in p.parts:
                h.update(p.relative_to(ROOT).as_posix().encode()+b'\0'+p.read_bytes()+b'\0')
    for p in sorted((ROOT/'examples').rglob('*.aev')):h.update(p.relative_to(ROOT).as_posix().encode()+b'\0'+p.read_bytes()+b'\0')
    for name in ('.gitattributes','aevc','aevc.cmd','aevc-reference','compiler_cmd.py','native_library.py','install.sh','install.cmd','smoke.sh','smoke.cmd','Dockerfile','compose.yaml','test.py','qualify.py','documentation_check.py','requirements-connectors.txt','requirements-web.txt'):
        p=ROOT/name;h.update(name.encode()+b'\0'+p.read_bytes()+b'\0')
    for p in sorted((ROOT/'.github/workflows').glob('*.yml')):h.update(p.relative_to(ROOT).as_posix().encode()+b'\0'+p.read_bytes()+b'\0')
    for folder in ('docs','wiki'):
        for p in sorted((ROOT/folder).rglob('*')):
            if p.is_file() and p.suffix in ('.md','.txt') and p.name != 'EXAMPLE-VERIFICATION.md':
                h.update(p.relative_to(ROOT).as_posix().encode()+b'\0'+p.read_bytes()+b'\0')
    for name in ('README.md','examples/README.md','examples/check_examples.py'):
        p=ROOT/name;h.update(name.encode()+b'\0'+p.read_bytes()+b'\0')
    return h.hexdigest()
def run():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--require-all',action='store_true');ap.add_argument('--require',nargs='*',choices=list(CASES));ap.add_argument('--json',type=Path,default=ROOT/'build/database-evidence.json');args=ap.parse_args()
    outcomes={}
    with tempfile.TemporaryDirectory() as d:
        d=Path(d)
        for driver,(variable,q) in CASES.items():
            value=os.environ.get(variable)
            if not value:
                outcomes[driver]={'status':'not_run','reason':'connection not configured'}
                print(driver+': NOT RUN');continue
            if driver=='mongodb' or driver=='redis':
                source='fn main()->void{print(db_command('+json.dumps(driver)+',env("AEVRIX_IT_CONNECTION"),'+json.dumps(q)+'));}'
            else:
                source='fn main()->void{print(db_scalar('+json.dumps(driver)+',env("AEVRIX_IT_CONNECTION"),'+json.dumps(q)+',env("AEVRIX_IT_PAYLOAD")));}'
            # Native persistent connection coverage: four parameters across
            # explicit rollback/commit. These are read-only transaction checks.
            if driver in ('postgres','mysql','mariadb'):
                query='SELECT $1::text || $2::text || $3::text || $4::text' if driver=='postgres' else 'SELECT CONCAT(?,?,?,?)'
                call='sql_scalar4(s,'+json.dumps(query)+',env("AEVRIX_IT_PAYLOAD"),""," | ","ok")'
                source=source[:-1]+'let s=sql_open('+json.dumps(driver)+',env("AEVRIX_IT_CONNECTION"));sql_begin(s);print('+call+');sql_rollback(s);sql_begin(s);print('+call+');sql_commit(s);}'
            file=d/'test.aev';file.write_text(source);exe=d/('test.exe' if sys.platform=='win32' else 'test')
            subprocess.run([*compiler_command(),'build',str(file),'-o',str(exe)],check=True,capture_output=True,timeout=60)
            env={**os.environ,'AEVRIX_IT_CONNECTION':value,'AEVRIX_IT_PAYLOAD':PAYLOAD,'AEVRIX_DB_BRIDGE':str(ROOT/'runtime/db_bridge.py'),'AEVRIX_PYTHON':sys.executable,'AEVRIX_DB_TIMEOUT_MS':'15000'}
            if driver in ('mysql','mariadb'):
                for key in ('HOST','PORT','USER','PASSWORD','LIBRARY'):
                    v=os.environ.get('AEVRIX_IT_'+driver.upper()+'_'+key)
                    if v is not None:env['AEVRIX_MYSQL_'+key]=v
            try:
                p=subprocess.run([str(exe)],env=env,capture_output=True,text=True,timeout=30)
                ok=p.returncode==0
                if ok:
                    result=p.stdout.strip()
                    if driver=='mongodb':ok=json.loads(result).get('ok') in (1,1.0)
                    elif driver=='redis':ok=json.loads(result) in (True,'PONG')
                    elif driver in ('postgres','mysql','mariadb'):ok=result.splitlines()==[PAYLOAD,PAYLOAD+" | ok",PAYLOAD+" | ok"]
                    else:ok=result==PAYLOAD
            except (subprocess.TimeoutExpired,ValueError,TypeError,AttributeError):ok=False
            outcomes[driver]={'status':'passed' if ok else 'failed'}
            print(driver+': '+outcomes[driver]['status'].upper())
    report={'source_sha256':digest(),'version':'1.0.0','ci_run_id':os.environ.get('GITHUB_RUN_ID',''),'ci_commit':os.environ.get('GITHUB_SHA',''),'platform':sys.platform,'architecture':platform.machine(),'connectors':outcomes,'note':'Read-only parameter round trips, native session transaction round trips or PING; requires explicit credentials. No connection values or raw driver output recorded.'}
    args.json.parent.mkdir(parents=True,exist_ok=True);args.json.write_text(json.dumps(report,indent=2)+'\n')
    required=set(CASES) if args.require_all else set(args.require or [])
    return int(any(x['status']=='failed' for x in outcomes.values()) or any(outcomes[k]['status']!='passed' for k in required))
if __name__=='__main__':raise SystemExit(run())
