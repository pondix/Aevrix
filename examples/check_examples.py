#!/usr/bin/env python3
"""Compile every documented tutorial; run only self-contained and local fixture cases."""
import os, sys, tempfile, subprocess, threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command
from docs.example_catalog import GROUPS
class Fixture(BaseHTTPRequestHandler):
    def do_GET(self):
        data=b'{"status":"ok"}'
        self.send_response(200);self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)
    def log_message(self,*args):pass

def main():
    compiler=compiler_command()
    server=ThreadingHTTPServer(('127.0.0.1',0),Fixture)
    thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
    compiled=ran=external=0
    try:
        with tempfile.TemporaryDirectory(prefix='aevrix-examples-') as tmp:
            for _,_,_,rows in GROUPS:
                for t in rows:
                    exe=Path(tmp)/(t['name']+('.exe' if sys.platform=='win32' else ''))
                    flags=['--kernels',t['kernels']] if t['kernels'] else []
                    for cmd in ([*compiler,'check',t['source'],*flags],[*compiler,'build',t['source'],*flags,'-o',str(exe),'--release']):
                        subprocess.run(cmd,cwd=ROOT,check=True,capture_output=True,text=True,timeout=120)
                    compiled+=1
                    if t['service']:
                        external+=1;print(t['name']+': compiled; external service not run',flush=True);continue
                    args=[a.replace('{fixture}',f'http://127.0.0.1:{server.server_port}/health') for a in t['check_args'] or []]
                    result=subprocess.run([str(exe),*args],cwd=tmp,env={**os.environ,**t['run_env']},check=True,capture_output=True,text=True,timeout=30,input=t["check_input"])
                    assert result.stdout.rstrip('\n')==t['expected'],(t['name'],result.stdout,t['expected'])
                    assert not result.stderr,(t['name'],result.stderr)
                    ran+=1;print(t['name']+': compiled and output verified',flush=True)
    finally:server.shutdown();server.server_close();thread.join()
    print(f'{compiled} compiled; {ran} local execution outputs passed; {external} external-service tutorials compile-only.')
if __name__=='__main__':main()
