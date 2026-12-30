import ctypes as c
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import unittest
import urllib.request
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command
from native_library import NativeLibraries
from aevrix.compiler import Parser, CompileError, generate
from aevrix.general import GeneralParser
from web.serve import handler
from http.server import ThreadingHTTPServer

class AevrixTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory();cls.d=Path(cls.tmp.name);cls.libs=NativeLibraries()
        cls.libp=cls.d/('kernels.dylib' if sys.platform=='darwin' else 'kernels.dll' if sys.platform=='win32' else 'kernels.so')
        subprocess.run([*compiler_command(),'build',str(ROOT/'examples/analytics.aev'),'-o',str(cls.libp),'--threads','4'],check=True,capture_output=True)
        cls.lib=cls.libs.load(cls.libp)
    @classmethod
    def tearDownClass(cls): cls.libs.close();cls.tmp.cleanup()
    def build(self,src,name='test',extra=()):
        source=self.d/(name+'.aev'); source.write_text(src); exe=self.d/(name+('.exe' if sys.platform=='win32' else ''))
        p=subprocess.run([*compiler_command(),'build',str(source),'-o',str(exe),*extra],capture_output=True,text=True)
        self.assertEqual(p.returncode,0,p.stderr);return exe
    def invoke(self,exe,*args,**kw):
        return subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,**kw)
    def test_01_program(self):
        exe=self.build((ROOT/'examples/hello.aev').read_text())
        self.assertEqual(self.invoke(exe).stdout,'Factorial: 3628800\n16\n')
    def test_02_general_typing(self):
        for src in [
            'fn main() -> void { let x = true + false; }',
            'fn main() -> void { let x = 1; x = 2; }',
            'fn main() -> u64 { if (true) {return 1;} }',
            'fn main() -> void { print("x", "y"); }',
            'fn main() -> void { while (1) {} }',
            'fn main() -> void { let x = "a" + "b"; }',
            'fn main() -> void { let x = 18446744073709551616; }',
        ]:
            with self.subTest(src=src),self.assertRaises(CompileError): GeneralParser(src).parse()
    def test_03_out_of_bounds(self):
        exe=self.build('fn main() -> void { let xs = array_u64(2); print(get_u64(xs, 2)); }')
        p=self.invoke(exe);self.assertNotEqual(p.returncode,0);self.assertIn('out of bounds',p.stderr)
    def test_04_div_zero(self):
        exe=self.build('fn main() -> void { print(1 / 0); }')
        p=self.invoke(exe);self.assertNotEqual(p.returncode,0);self.assertIn('division by zero',p.stderr)
    def test_05_wrap_math(self):
        exe=self.build('fn main() -> void { print(18446744073709551615 + 1); print(true); print(1.5 + 2.0); }')
        self.assertEqual(self.invoke(exe).stdout,'0\ntrue\n3.5\n')
    def test_06_forward_recursion(self):
        exe=self.build('fn main() -> void { print(f(5)); } fn f(n: u64) -> u64 { if (n==0) {return 1;} else {return n*f(n-1);} }')
        self.assertEqual(self.invoke(exe).stdout,'120\n')
    def test_07_files_and_stdin(self):
        exe=self.build('fn main() -> void { let s=read_stdin(100); write_file(arg(1),s); print(read_file(arg(1))); }')
        self.assertEqual(self.invoke(exe,self.d/'data.txt',input='hello').stdout,'hello\n')
    def test_08_sqlite_parameterized(self):
        exe=self.build('fn main() -> void { let a=db_exec0("sqlite",arg(1),"CREATE TABLE t(s TEXT)"); let n=db_exec("sqlite",arg(1),"INSERT INTO t VALUES (?)",arg(2)); print(n); print(db_scalar("sqlite",arg(1),"SELECT s FROM t WHERE s=?",arg(2))); }')
        payload="x'); DROP TABLE t; --"
        self.assertEqual(self.invoke(exe,self.d/'test.sqlite',payload).stdout,'1\n'+payload+'\n')
    def test_09_kernel_validation(self):
        f=self.lib.av_filtered_revenue;U=c.c_uint64;P=c.POINTER(U);N=c.c_size_t
        f.argtypes=[P,N,P,N,P,N,U,P];f.restype=c.c_int
        a=(U*3)(2,3,4);b=(U*3)(5,6,7);r=(U*3)(0,1,1);out=U(999)
        self.assertEqual(f(a,3,b,3,r,3,1,c.byref(out)),0);self.assertEqual(out.value,46)
        self.assertEqual(f(a,3,b,2,r,3,1,c.byref(out)),2)
        self.assertEqual(f(None,0,None,0,None,0,1,c.byref(out)),0);self.assertEqual(out.value,0)
        self.assertEqual(f(None,3,b,3,r,3,1,c.byref(out)),1)
    def test_10_parallel_odd_size_wrap(self):
        f=self.lib.av_moments;U=c.c_uint64;P=c.POINTER(U);N=c.c_size_t
        f.argtypes=[P,N,P];f.restype=c.c_int
        n=1048579;xs=(U*n)()
        for i in range(n): xs[i]=(1<<64)-1 if i%2 else 3
        out=U();self.assertEqual(f(xs,n,c.byref(out)),0)
        self.assertEqual(out.value,((n+1)//2*12)&((1<<64)-1))
    def test_11_f64_order(self):
        f=self.lib.av_dot;D=c.c_double;P=c.POINTER(D);N=c.c_size_t
        f.argtypes=[P,N,P,N,P];f.restype=c.c_int
        a=(D*4)(1e16,1,-1e16,2);b=(D*4)(1,1,1,1);out=D()
        self.assertEqual(f(a,4,b,4,c.byref(out)),0);self.assertEqual(out.value,2.0)
    def test_12_fusion(self):
        src='kernel f(v: u64[]) -> u64 { return sum(v) + sum(v) + sum(v*v); }'
        code,_=generate(Parser(src).parse())
        self.assertEqual(code.count('for (size_t i'),1)
        self.assertEqual(code.count('uint64_t r'),2)
    def test_13_kernel_type_errors(self):
        for src in ['kernel a(v:u64[])->u64{return count(v);}', 'kernel a(v:u64[])->u64{return sum(v + sum(v));}', 'kernel a(v:u64[])->bool{return v == 0;}']:
            with self.subTest(src=src),self.assertRaises(CompileError): Parser(src).parse()
    def test_14_hybrid(self):
        exe=self.build((ROOT/'examples/hybrid.aev').read_text(),extra=('--kernels',str(ROOT/'examples/analytics.aev'),'--threads','4'))
        self.assertEqual(self.invoke(exe).stdout,'40\n')
    def test_15_bridge_protocol(self):
        helper=self.d/'stub.py';helper.write_text("""import sys
def get():
    n=int(sys.stdin.buffer.readline());return sys.stdin.buffer.read(n).decode()
v=[get() for _ in range(6)]
assert v==['sqlserver','secret','SELECT ?', 'hello','1','scalar']
sys.stdout.write('OK\\nhello')
""")
        exe=self.build('fn main() -> void { print(db_scalar("sqlserver","secret","SELECT ?","hello")); }')
        p=self.invoke(exe,env={**os.environ,'AEVRIX_DB_BRIDGE':str(helper),'AEVRIX_PYTHON':sys.executable})
        self.assertEqual(p.returncode,0,p.stderr);self.assertEqual(p.stdout,'hello\n')
    def test_bridge_line_endings(self):
        helper=self.d/'bridge_endings.py'
        exe=self.build('fn main() -> void { print(length(db_scalar("sqlserver","secret","SELECT ?","hello"))); }',name='bridge_endings')
        for header in (b'OK\n',b'OK\r\n'):
            with self.subTest(header=header):
                payload=b'one\r\ntwo\nthree'
                helper.write_text('import sys\nsys.stdout.buffer.write('+repr(header+payload)+')\n')
                p=self.invoke(exe,env={**os.environ,'AEVRIX_DB_BRIDGE':str(helper),'AEVRIX_PYTHON':sys.executable})
                self.assertEqual(p.returncode,0,p.stderr);self.assertEqual(p.stdout,str(len(payload))+'\n')
    def test_bridge_rejects_malformed_response(self):
        helper=self.d/'bridge_invalid.py'
        exe=self.build('fn main() -> void { print(db_scalar("sqlserver","secret","SELECT ?","hello")); }',name='bridge_invalid')
        for response in (b'OK\rXhello',b'NO\nhello',b'OK\nhello\x00world',b'OK\r\nhello\x00world'):
            with self.subTest(response=response):
                helper.write_text('import sys\nsys.stdout.buffer.write('+repr(response)+')\n')
                p=self.invoke(exe,env={**os.environ,'AEVRIX_DB_BRIDGE':str(helper),'AEVRIX_PYTHON':sys.executable})
                self.assertNotEqual(p.returncode,0)
                self.assertIn('invalid bridge response',p.stderr)
    def test_16_cgi(self):
        exe=self.build((ROOT/'examples/web.aev').read_text())
        p=self.invoke(exe,env={**os.environ,'PATH_INFO':'/health'})
        self.assertEqual(p.returncode,0);self.assertIn('{"status":"ok"}',p.stdout)
    def test_18_memory_limit(self):
        exe=self.build('fn main() -> void { let xs=array_u64(10000); print(size_u64(xs)); }')
        p=self.invoke(exe,env={**os.environ,'AEVRIX_MEMORY_LIMIT':'1024'})
        self.assertNotEqual(p.returncode,0);self.assertIn('memory budget exceeded',p.stderr)
    def test_19_eval_order(self):
        exe=self.build('fn f(x:u64)->u64{print(x);return x;} fn main()->void{print(f(1)+f(2)); if (false && f(3)==3) {print(9);} if (true || f(4)==4) {print(5);} }')
        self.assertEqual(self.invoke(exe).stdout,'1\n2\n3\n5\n')
    def test_20_signed_checked(self):
        exe=self.build('fn main()->void{let a=to_i64(3);print(-a*to_i64(2));}')
        self.assertEqual(self.invoke(exe).stdout,'-6\n')
        exe=self.build('fn main()->void{print(to_i64(9223372036854775807)+to_i64(1));}',name='overflow')
        p=self.invoke(exe);self.assertNotEqual(p.returncode,0);self.assertIn('overflow',p.stderr)
    def test_17_http(self):
        exe=self.build((ROOT/'examples/web.aev').read_text())
        srv=ThreadingHTTPServer(('127.0.0.1',0),handler(str(exe)))
        thread=threading.Thread(target=srv.serve_forever,daemon=True);thread.start()
        try:
            with urllib.request.urlopen(f'http://127.0.0.1:{srv.server_port}/health',timeout=5) as r:
                self.assertEqual(r.status,200);self.assertEqual(json.load(r),{'status':'ok'})
        finally:srv.shutdown();srv.server_close();thread.join()
if __name__=='__main__':unittest.main(verbosity=2)
