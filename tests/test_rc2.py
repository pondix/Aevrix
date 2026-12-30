"""Regression and native ABI tests for RC2."""
import ctypes as c
import os,subprocess,sys,tempfile,unittest,random
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command
from native_library import NativeLibraries
from aevrix.modules import load_project
from aevrix.compiler import CompileError,Parser,generate
U=c.c_uint64; N=c.c_size_t; P=c.POINTER(U)
class RC2(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory();cls.d=Path(cls.tmp.name);cls.libs=NativeLibraries()
        cls.exe=cls.d/('program.exe' if sys.platform=='win32' else 'program')
        cls.lib=cls.d/('maps.dll' if sys.platform=='win32' else 'maps.dylib' if sys.platform=='darwin' else 'maps.so')
        subprocess.run([*compiler_command(),'build',str(ROOT/'examples/maps.aev'),'-o',str(cls.lib),'--threads','4'],check=True,capture_output=True)
        cls.dll=cls.libs.load(cls.lib)
        cls.mix=cls.dll.av_mix;cls.mix.argtypes=[P,N,P,N,P,N];cls.mix.restype=c.c_int
    @classmethod
    def tearDownClass(cls):
        del cls.mix,cls.dll;cls.libs.close();cls.tmp.cleanup()
    def compile_run(self,source=None,path=None,opts=()):
        if path is None:
            path=self.d/'source.aev';path.write_text(source)
        p=subprocess.run([*compiler_command(),'build',str(path),'-o',str(self.exe),*opts],capture_output=True,text=True,timeout=60)
        self.assertEqual(p.returncode,0,p.stderr)
        return subprocess.run([str(self.exe)],capture_output=True,text=True,timeout=15)
    def test_import_project(self):
        p=self.compile_run(path=ROOT/'examples/project/main.aev')
        self.assertEqual((p.returncode,p.stdout),(0,'55\n144\n'))
    def test_import_diamond_and_bounds(self):
        d=self.d/'modules';d.mkdir()
        (d/'main.aev').write_text('import "a.aev"; import "b.aev"; fn main()->void{print(f());}')
        (d/'a.aev').write_text('import "common.aev";')
        (d/'b.aev').write_text('import "common.aev";')
        (d/'common.aev').write_text('fn f()->u64{return 123;}')
        project=load_project(d/'main.aev');self.assertEqual(len(project.files),4)
        p=self.compile_run(path=d/'main.aev');self.assertEqual((p.returncode,p.stdout),(0,'123\n'))
        (d/'common.aev').write_text('import "a.aev";')
        with self.assertRaisesRegex(CompileError,'cycle'):load_project(d/'main.aev')
        (d/'a.aev').write_text('import "../source.aev";')
        with self.assertRaisesRegex(CompileError,'escapes'):load_project(d/'main.aev')
    def test_import_diagnostics(self):
        d=self.d/'diagnostic';d.mkdir()
        (d/'main.aev').write_text('import "bad.aev"; fn main()->void{}')
        (d/'bad.aev').write_text('fn bad()->void{ print(@); }')
        with self.assertRaisesRegex(CompileError,r'bad.aev:1:'):load_project(d/'main.aev')
    def test_maps_differential(self):
        rng=random.Random(921)
        for n in (0,1,7,129,1048583):
            a=(U*n)(*(rng.randrange(2**64) for _ in range(n))); b=(U*n)(*(rng.randrange(2**64) for _ in range(n)));out=(U*n)()
            self.assertEqual(self.mix(a,n,b,n,out,n),0)
            self.assertTrue(all(out[i]==((a[i]^b[i])*3)&(2**64-1) for i in range(n)))
    def test_maps_abi(self):
        a=(U*8)(*range(8));b=(U*8)();out=(U*8)()
        self.assertEqual(self.mix(None,0,None,0,None,0),0)
        self.assertEqual(self.mix(a,8,b,7,out,8),2)
        self.assertEqual(self.mix(a,8,b,8,None,8),1)
        self.assertEqual(self.mix(a,8,b,8,a,8),3)
        self.assertEqual(self.mix(a,7,b,7,c.cast(c.byref(a,8),P),7),3)
        self.assertEqual(self.mix(a,8,a,8,out,8),0)
        huge=(2**(c.sizeof(N)*8)-1)//8+1
        self.assertEqual(self.mix(a,huge,b,huge,out,huge),4)
    def test_maps_f64_strict(self):
        D=c.c_double;DP=c.POINTER(D);f=self.dll.av_affine
        f.argtypes=[DP,N,D,D,DP,N];f.restype=c.c_int
        for n in (0,7,1048589):
            a=(D*n)(*((i%101-50)/8.0 for i in range(n)));out=(D*n)()
            self.assertEqual(f(a,n,2.25,-0.5,out,n),0)
            self.assertTrue(all(out[i]==a[i]*2.25-0.5 for i in range(n)))
    def test_maps_bool_standalone(self):
        path=self.d/'bool.aev';path.write_text('kernel positive(x:f64[])->bool[]{return x>0.0;}')
        libpath=self.lib.with_name('bool'+self.lib.suffix)
        subprocess.run([*compiler_command(),'build',str(path),'-o',str(libpath)],check=True,capture_output=True)
        lib=self.libs.load(libpath);D=c.c_double;B=c.c_bool
        f=lib.av_positive;f.argtypes=[c.POINTER(D),N,c.POINTER(B),N];f.restype=c.c_int
        a=(D*4)(-1.0,-0.0,0.01,2.0);out=(B*4)()
        self.assertEqual(f(a,4,out,4),0);self.assertEqual(list(out),[False,False,True,True])
    def test_maps_general_program(self):
        p=self.compile_run(path=ROOT/'examples/array_pipeline.aev',opts=('--kernels',str(ROOT/'examples/maps.aev'),'--threads','4'))
        self.assertEqual((p.returncode,p.stdout),(0,'21\n12\n'))
    def test_maps_types_and_cse(self):
        with self.assertRaises(CompileError):Parser('kernel f(x:u64[])->u64[]{return sum(x);}').parse()
        with self.assertRaises(CompileError):Parser('kernel f(x:u64[])->u64{return x;}').parse()
        code,_=generate(Parser('kernel f(x:u64[])->u64[]{let a=x*x;return a+a;}').parse())
        self.assertEqual(code.count('p0[i] * p0[i]'),1)
    def test_prepared_reuse(self):
        p=self.compile_run(path=ROOT/'examples/prepared.aev')
        self.assertEqual((p.returncode,p.stdout),(0,'999\nitem-999\n1.5\ntrue\n'))
    def test_prepared_lifetime(self):
        p=self.compile_run('''fn make()->stmt {let db=sqlite_open(":memory:");return sqlite_prepare(db,"SELECT ?");}
        fn main()->void{if(true){let st=make();let alias=st;sqlite_bind_str(st,1,concat("hello"," world"));if(sqlite_step(alias)){print(sqlite_column_str(st,0));}print(sqlite_step(st));sqlite_reset(st);sqlite_bind_i64(st,1,-to_i64(42));if(sqlite_step(st)){print(sqlite_column_i64(st,0));}}print(memory_live());}''')
        self.assertEqual((p.returncode,p.stdout),(0,'hello world\nfalse\n-42\n0\n'))
    def test_prepared_validation(self):
        for body,msg in (
          ('print(sqlite_step(s));','not bound'),
          ('sqlite_bind_u64(s,0,1);','1-based'),
          ('sqlite_bind_u64(s,1,18446744073709551615);','signed integer'),
          ('sqlite_bind_u64(s,1,1);print(sqlite_step(s));print(sqlite_column_str(s,0));','not text'),
          ('sqlite_bind_u64(s,1,1);print(sqlite_step(s));print(sqlite_step(s));print(sqlite_step(s));','reset'),
          ('sqlite_bind_u64(s,1,1);sqlite_reset(s);print(sqlite_step(s));','not bound'),
          ('print(sqlite_column_count(s));print(sqlite_column_u64(s,0));','current row'),
          ('sqlite_bind_u64(s,1,1);print(sqlite_execute(s));','non-row')):
            with self.subTest(body=body):
                p=self.compile_run('fn main()->void{let db=sqlite_open(":memory:");let s=sqlite_prepare(db,"SELECT ?");'+body+'}')
                self.assertNotEqual(p.returncode,0);self.assertIn(msg,p.stderr)
