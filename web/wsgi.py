"""WSGI adapter for trusted native Aevrix CGI programs.

Host with a real WSGI server behind TLS/reverse proxy; this module does not
implement an internet-facing HTTP server.
"""
import os
import re
import signal
import subprocess
import tempfile
import threading
from http import HTTPStatus
from pathlib import Path
MAX_BODY=1024*1024
MAX_OUTPUT=2*1024*1024
HEADERS={'content-type','cache-control','location','set-cookie','vary','etag','expires','last-modified','content-language'}
def kill_process(proc):
    try:
        if os.name=='posix':os.killpg(proc.pid,signal.SIGKILL)
        else:proc.kill()
    except ProcessLookupError:pass
def run_bounded(program,body,env,timeout):
    chunks=[];size=0;overflow=False
    with tempfile.TemporaryFile() as inp:
        inp.write(body);inp.seek(0)
        proc=subprocess.Popen([str(program)],stdin=inp,stdout=subprocess.PIPE,stderr=subprocess.DEVNULL,
            env=env,start_new_session=os.name=='posix')
        def read():
            nonlocal size,overflow
            try:
                while True:
                    data=os.read(proc.stdout.fileno(),min(65536,MAX_OUTPUT+1-size))
                    if not data:return
                    size+=len(data)
                    if size>MAX_OUTPUT:
                        overflow=True;kill_process(proc);return
                    chunks.append(data)
            except OSError:return
        reader=threading.Thread(target=read,daemon=True);reader.start()
        try:
            proc.wait(timeout=timeout)
            reader.join(1)
            if reader.is_alive():kill_process(proc);reader.join(1)
        except subprocess.TimeoutExpired:
            kill_process(proc);proc.wait(timeout=2);reader.join(1);return None
        finally:
            proc.stdout.close()
        if reader.is_alive() or overflow or proc.returncode:return None
        return b''.join(chunks)
def parse_cgi(data):
    head,sep,body=data.partition(b'\r\n\r\n')
    if not sep or len(head)>8192:head,sep,body=data.partition(b'\n\n')
    if not sep or len(head)>8192:raise ValueError('bad CGI response')
    status=200;status_seen=False;headers=[];seen=set()
    for line in head.decode('ascii').splitlines():
        key,sep,value=line.partition(':');value=value.strip();lower=key.lower()
        if not sep or not re.fullmatch(r'[A-Za-z0-9-]+',key) or any(ord(v)<32 or ord(v)>126 for v in value):raise ValueError('invalid CGI header')
        if lower=='status':
            if status_seen:raise ValueError('duplicate CGI status')
            status=int(value.split(' ',1)[0]);status_seen=True
            if not 200<=status<=599:raise ValueError('invalid CGI status')
        elif lower in HEADERS:
            if lower in seen and lower!='set-cookie':raise ValueError('duplicate CGI header')
            seen.add(lower);headers.append((key,value))
    if 'content-type' not in seen:raise ValueError('missing CGI content type')
    if status in (204,304):body=b''
    try:reason=HTTPStatus(status).phrase
    except ValueError:reason='Application response'
    headers.append(('Content-Length',str(len(body))))
    return f'{status} {reason}',headers,body
def create_app(program,timeout=5,max_concurrency=8):
    program=Path(program).resolve()
    if not program.is_file() or not os.access(program,os.X_OK):raise ValueError('trusted native executable required')
    if not 0<timeout<=60 or not 1<=max_concurrency<=128:raise ValueError('invalid WSGI resource limits')
    slots=threading.BoundedSemaphore(max_concurrency)
    def app(environ,start_response):
        def error(status,msg):
            data=msg.encode()
            start_response(status,[('Content-Type','text/plain; charset=utf-8'),('Content-Length',str(len(data)))])
            return [data]
        raw=environ.get('CONTENT_LENGTH') or '0'
        if len(raw)>12 or not raw.isdigit() or int(raw)>MAX_BODY:return error('400 Bad Request','Invalid request body')
        if not slots.acquire(blocking=False):return error('503 Service Unavailable','Application busy')
        try:
            n=int(raw);body=environ['wsgi.input'].read(n)
            if len(body)!=n:return error('400 Bad Request','Incomplete request')
            env={**os.environ,'GATEWAY_INTERFACE':'CGI/1.1'}
            for key in ('REQUEST_METHOD','PATH_INFO','QUERY_STRING','CONTENT_TYPE','SERVER_PROTOCOL','SCRIPT_NAME','REMOTE_ADDR'):
                env[key]=str(environ.get(key,''))
            env['CONTENT_LENGTH']=raw
            output=run_bounded(program,body,env,timeout)
            if output is None:return error('502 Bad Gateway','Application failed or exceeded its limits')
            status,headers,data=parse_cgi(output)
            start_response(status,headers)
            return [b'' if environ.get('REQUEST_METHOD')=='HEAD' else data]
        except (ValueError,OSError,UnicodeError,subprocess.TimeoutExpired):return error('502 Bad Gateway','Application response invalid')
        finally:slots.release()
    return app
def from_env():
    return create_app(os.environ['AEVRIX_WEB_PROGRAM'],float(os.environ.get('AEVRIX_WEB_TIMEOUT','5')),int(os.environ.get('AEVRIX_WEB_CONCURRENCY','8')))
