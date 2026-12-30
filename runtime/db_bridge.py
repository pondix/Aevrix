#!/usr/bin/env python3
"""Aevrix optional database adapters. Run only as the compiler runtime helper."""
import json
import os
import sys
from urllib.parse import urlparse, unquote

LIMIT=16*1024*1024
def frame(stream):
    line=stream.readline(32)
    if not line.endswith(b'\n'): raise ValueError('bad frame')
    n=int(line)
    if not 0<=n<=LIMIT: raise ValueError('frame size')
    b=stream.read(n)
    if len(b)!=n: raise ValueError('truncated frame')
    return b.decode('utf-8')
def first(row):
    if row is None or len(row)==0 or row[0] is None: raise ValueError('empty or NULL scalar')
    if isinstance(row[0],(bytes,bytearray,memoryview)): raise ValueError('binary scalar')
    return str(row[0])
def sql_dbapi(cx,q,p,kind):
    try:
        cur=cx.cursor()
        try:
            if p is None: cur.execute(q)
            else: cur.execute(q,[p])
            if kind=='scalar':
                if cur.description is None: raise ValueError('expected query')
                result=first(cur.fetchone())
            else:
                if cur.description is not None: raise ValueError('expected non-query')
                result=str(max(0,cur.rowcount))
            cx.commit()
            return result
        finally: cur.close()
    except Exception:
        cx.rollback()
        raise
    finally: cx.close()
def route(driver,conn,q,p,kind):
    if driver in ('sqlserver','odbc'):
        import pyodbc
        return sql_dbapi(pyodbc.connect(conn,timeout=5),q,p,kind)
    if driver=='oracle':
        import oracledb
        return sql_dbapi(oracledb.connect(user=os.environ['AEVRIX_ORACLE_USER'],
            password=os.environ['AEVRIX_ORACLE_PASSWORD'],dsn=conn),q,p,kind)
    if driver=='clickhouse':
        import clickhouse_connect
        u=urlparse(conn)
        if u.scheme not in ('http','https') or not u.hostname: raise ValueError('ClickHouse URL')
        client=clickhouse_connect.get_client(host=u.hostname,port=u.port or (8443 if u.scheme=='https' else 8123),
            secure=u.scheme=='https',username=unquote(u.username or 'default'),password=unquote(u.password or ''),
            database=unquote(u.path.lstrip('/') or 'default'),connect_timeout=5,send_receive_timeout=15)
        try:
            params=None if p is None else {'p':p}
            if kind=='scalar': return first(next(iter(client.query(q,parameters=params).result_rows),None))
            client.command(q,parameters=params)
            return '0' # ClickHouse command affected-row count is not exposed by this adapter.
        finally: client.close()
    if driver=='mongodb' and kind=='command':
        from pymongo import MongoClient
        from bson.json_util import dumps
        command=json.loads(q)
        if not isinstance(command,dict) or not command: raise ValueError('expected MongoDB command object')
        with MongoClient(conn,serverSelectionTimeoutMS=5000,connectTimeoutMS=5000,socketTimeoutMS=15000) as client:
            return dumps(client.get_default_database().command(command))
    if driver=='redis' and kind=='command':
        import redis
        command=json.loads(q)
        if not isinstance(command,list) or not command or not all(isinstance(x,str) for x in command): raise ValueError('expected Redis command string array')
        client=redis.Redis.from_url(conn,decode_responses=True,socket_connect_timeout=5,socket_timeout=15)
        try: return json.dumps(client.execute_command(*command),ensure_ascii=False,default=lambda v: sorted(v) if isinstance(v,set) else str(v))
        finally: client.close()
    raise ValueError('unsupported adapter or operation')
def main():
    try:
        stream=sys.stdin.buffer
        driver,conn,q,param,has_param,kind=[frame(stream) for _ in range(6)]
        if has_param not in ('0','1') or kind not in ('scalar','exec','command') or stream.read(1): raise ValueError('invalid request')
        result=route(driver,conn,q,param if has_param=='1' else None,kind).encode('utf-8')
        if len(result)>LIMIT or b'\x00' in result: raise ValueError('invalid result size or content')
        sys.stdout.buffer.write(b'OK\n'+result)
        return 0
    except Exception as e:
        # Never print the connection URL, credentials, query, or exception text.
        print('Aevrix database bridge: '+type(e).__name__,file=sys.stderr)
        return 1
if __name__=='__main__': raise SystemExit(main())
