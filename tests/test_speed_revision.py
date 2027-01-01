"""Ownership transfers, ordered dot products, and synchronous worker lifetimes."""
import ctypes as c
import concurrent.futures
import os, random, struct, subprocess, sys, tempfile, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command
from native_library import NativeLibraries

class SpeedRevisionTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.d=Path(self.tmp.name)

    def build(self,source,kernel=False,extra=()):
        p=self.d/'case.aev';p.write_text(source)
        suffix=('.dylib' if sys.platform=='darwin' else '.dll' if sys.platform=='win32' else '.so') if kernel else ('.exe' if sys.platform=='win32' else '')
        exe=self.d/('case'+suffix)
        r=subprocess.run([*compiler_command(),'build',str(p),'-o',str(exe),*extra],capture_output=True,text=True,timeout=120)
        self.assertEqual(r.returncode,0,r.stderr)
        return exe

    def test_move_owned_return_and_alias(self):
        exe=self.build('''
struct Payload { values: u64s, text: str }
fn make(v:u64)->Payload { return Payload([v,v+1], to_str(v)); }
fn copy(p:Payload)->Payload { return p; }
let initial=memory_live()
for i in range(1000) {
  var p=make(i)
  let alias=copy(p)
  p.values=[9,8]
  p.text=to_str(88)
  assert(alias.values[0]==i)
  assert(alias.text==to_str(i))
  p=make(i+2)
  assert(p.values[0]==i+2)
}
print(memory_live()-initial)
''')
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        self.assertEqual(r.returncode,0,r.stderr)
        self.assertEqual(r.stdout,'0\n')

    def test_snapshot_iteration_and_early_return(self):
        exe=self.build('''
fn first()->u64 { for v in [4,5,6] { return v; } return 0; }
let initial=memory_live()
var a=[1,2,3]
var total=0
for v in a {
  a=[99]
  total+=v
}
assert(total==6)
assert(first()==4)
print("ok")
''')
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        self.assertEqual(r.returncode,0,r.stderr);self.assertEqual(r.stdout,'ok\n')

    def test_strict_dot_exact_order(self):
        exe=self.build('kernel dot(a:f64[],b:f64[])->f64{return sum(a*b);}',True,('--threads','4'))
        with NativeLibraries() as libs:
            lib=libs.load(exe);f=lib.av_dot;D=c.c_double;N=c.c_size_t;P=c.POINTER(D)
            f.argtypes=[P,N,P,N,P];f.restype=c.c_int
            rng=random.Random(822)
            for n in (0,1,2,3,7,17,1001,262149):
                a=(D*n)(*(rng.choice([1e16,-1e16,1.0,0.125,-0.5]) for _ in range(n)))
                b=(D*n)(*(rng.choice([1.0,0.25,-2.0]) for _ in range(n)))
                out=D();expected=0.0
                for i in range(n):expected+=a[i]*b[i]
                self.assertEqual(f(a,n,b,n,c.byref(out)),0)
                self.assertEqual(struct.pack('d',out.value),struct.pack('d',expected))
                if n:self.assertEqual(f(a,n,b,n-1,c.byref(out)),2)

    def test_parallel_reentrant_map_and_reduction(self):
        exe=self.build('kernel agg(a:u64[])->u64{return sum(a*a);} kernel map(a:u64[])->u64[]{return a*3;}',True,('--threads','4'))
        with NativeLibraries() as libs:
            lib=libs.load(exe);U=c.c_uint64;N=c.c_size_t;P=c.POINTER(U);mask=(1<<64)-1
            g=lib.av_agg;g.argtypes=[P,N,P];g.restype=c.c_int
            f=lib.av_map;f.argtypes=[P,N,P,N];f.restype=c.c_int
            def check(n):
                vals=[(i*391231+8)&mask for i in range(n)]
                a=(U*n)(*vals);b=(U*n)();out=U()
                assert g(a,n,c.byref(out))==0
                assert out.value==sum(v*v for v in vals)&mask
                assert f(a,n,b,n)==0
                assert all(x==(y*3)&mask for x,y in zip(b,vals))
                if n:assert f(a,n,a,n)==3
                return True
            with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
                self.assertTrue(all(pool.map(check,[0,1,262145,1048579])))

if __name__=='__main__':unittest.main()
