#!/usr/bin/env python3
"""Local development HTTP adapter for an Aevrix CGI executable."""
import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import re
import subprocess
from urllib.parse import urlsplit
MAX_BODY=1024*1024
MAX_OUTPUT=2*1024*1024

def handler(program):
    class Handler(BaseHTTPRequestHandler):
        def do_GET(self): self.run_app()
        def do_POST(self): self.run_app()
        def run_app(self):
            try:
                raw=self.headers.get('Content-Length','0')
                if self.headers.get('Transfer-Encoding') or not raw.isdigit() or int(raw)>MAX_BODY:
                    self.send_error(400,'Unsupported request body'); return
                body=self.rfile.read(int(raw))
                if len(body)!=int(raw): self.send_error(400); return
                url=urlsplit(self.path)
                env={**os.environ,'GATEWAY_INTERFACE':'CGI/1.1','REQUEST_METHOD':self.command,
                     'PATH_INFO':url.path,'QUERY_STRING':url.query,'CONTENT_LENGTH':raw,
                     'CONTENT_TYPE':self.headers.get('Content-Type',''),'SERVER_PROTOCOL':self.request_version}
                result=subprocess.run([program],input=body,stdout=subprocess.PIPE,stderr=subprocess.DEVNULL,env=env,timeout=5)
                if result.returncode or len(result.stdout)>MAX_OUTPUT: raise ValueError('app failure')
                head,sep,data=result.stdout.partition(b'\r\n\r\n')
                if not sep: head,sep,data=result.stdout.partition(b'\n\n')
                if not sep or len(head)>8192: raise ValueError('invalid CGI headers')
                headers=[]; status=200
                for line in head.decode('ascii').splitlines():
                    key,sep,value=line.partition(':'); value=value.strip()
                    if not sep or not re.fullmatch(r'[A-Za-z0-9-]+',key) or any(ord(c)<32 or ord(c)>126 for c in value): raise ValueError('bad header')
                    if key.lower()=='status':
                        status=int(value.split(' ',1)[0])
                        if not 200<=status<=599: raise ValueError('bad status')
                    elif key.lower() in ('content-type','cache-control','location','set-cookie','vary','etag'):
                        headers.append((key,value))
                if not any(k.lower()=='content-type' for k,v in headers): raise ValueError('missing content type')
                self.send_response(status)
                for k,v in headers: self.send_header(k,v)
                self.send_header('Content-Length',str(len(data))); self.end_headers(); self.wfile.write(data)
            except (ValueError,OSError,subprocess.TimeoutExpired):
                self.send_error(502,'Application execution failed')
    return Handler
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('program',type=Path);p.add_argument('--port',type=int,default=8080)
    args=p.parse_args()
    app=args.program.resolve()
    if not app.is_file() or not os.access(app,os.X_OK): p.error('compiled executable required')
    server=ThreadingHTTPServer(('127.0.0.1',args.port),handler(str(app)))
    print(f'Listening on http://127.0.0.1:{server.server_port}',flush=True)
    try: server.serve_forever()
    except KeyboardInterrupt: pass
    finally: server.server_close()
if __name__=='__main__': main()
