"""Direct LLVM backend: actual native objects, C ABI validation and parity."""
import ctypes as c
import concurrent.futures
import math
import random
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command
from native_library import NativeLibraries

U=c.c_uint64;D=c.c_double;N=c.c_size_t;B=c.c_bool
MASK=(1<<64)-1
SUFFIX='.dll' if sys.platform=='win32' else '.dylib' if sys.platform=='darwin' else '.so'
KERNEL='''
kernel mix(a:u64[],b:u64[],shift:u64)->u64[]{ return ((a ^ b) + 9) << shift; }
kernel combined(a:u64[],b:u64[],limit:u64,flag:bool)->u64 {
    let pick=select((a>limit)&&flag,a*b,b+1);
    return sum(pick)+sum(a*a)+count(a!=b);
}
kernel bool_map(a:bool[],b:bool[])->bool[]{return a||!b;}
kernel strict_dot(a:f64[],b:f64[])->f64{return sum(a*b);}
kernel float_map(a:f64[],b:f64[],scale:f64)->f64[]{return select(b!=0.0,a/b + scale,-a);}
kernel float_reduce(a:f64[])->f64{return sum(a + 0.125);}
kernel fused(a:u64[],b:u64[])->u64{return sum(a)+sum(a*b)+sum(b);}
kernel masked(a:u64[],b:u64[],selector:u64[],wanted:u64)->u64{
    return sum(select(selector==wanted,a*b,0));
}
kernel simple_map(a:u64[],b:u64[])->u64[]{return (a^b)*3;}
'''
def call(lib,name,types):
    f=getattr(lib,'av_'+name);f.argtypes=types;f.restype=c.c_int;return f

class LLVMBackendTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory();cls.d=Path(cls.tmp.name)
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.src=cls.d/'all.aev';cls.src.write_text(KERNEL)
        cls.libs=NativeLibraries();cls.addClassCleanup(cls.libs.close)
        cls.compilers={}
        for width in ('1','2','4','8','auto'):
            dest=cls.d/('llvm'+width+SUFFIX)
            cls.invoke('build',cls.src,'-o',dest,'--backend','llvm','--llvm-vector-width',width,'--threads','4')
            cls.compilers[width]=cls.libs.load(dest)
        dest=cls.d/('c'+SUFFIX)
        cls.invoke('build',cls.src,'-o',dest,'--threads','4')
        cls.compilers['C']=cls.libs.load(dest)

    @classmethod
    def invoke(cls,*args,ok=True):
        p=subprocess.run([*compiler_command(),*map(str,args)],capture_output=True,text=True,timeout=180)
        if ok and p.returncode:raise AssertionError(p.stderr+'\n'+p.stdout)
        return p

    def test_ir_emission_and_safe_vector_selection(self):
        path=self.d/'all.ll';self.invoke('emit-ir',self.src,'-o',path,'--llvm-vector-width','4')
        text=path.read_text()
        self.assertIn('define hidden void @av_ir_leaf_mix',text)
        self.assertIn('<4 x i64>',text)
        self.assertIn('and i64 %len, -4',text)
        strict=text.split('@av_ir_leaf_strict_dot',1)[1].split('}',1)[0]
        self.assertNotIn('<4 x double>',strict)
        self.assertNotIn('fadd fast',strict)
        lazy=text.split('@av_ir_leaf_float_map',1)[1].split('}',1)[0]
        self.assertIn('phi double',lazy)
        self.assertNotIn('<4 x double>',lazy)

    def test_integer_map_reduce_and_broadcast(self):
        rng=random.Random(912)
        for n in (0,1,2,3,7,8,9,65,1029):
            aa=[rng.getrandbits(64) for _ in range(n)];bb=[rng.getrandbits(64) for _ in range(n)]
            a=(U*n)(*aa);b=(U*n)(*bb);out=(U*n)()
            for name,lib in self.compilers.items():
                with self.subTest(n=n,backend=name):
                    f=call(lib,'mix',[c.POINTER(U),N,c.POINTER(U),N,U,c.POINTER(U),N])
                    for shift in (0,1,63,64,127):
                        self.assertEqual(f(a,n,b,n,shift,out,n),0)
                        self.assertEqual(list(out),[(((x^y)+9)<<(shift&63))&MASK for x,y in zip(aa,bb)])
                    g=call(lib,'combined',[c.POINTER(U),N,c.POINTER(U),N,U,B,c.POINTER(U)])
                    for flag in (False,True):
                        s=U();limit=1<<63
                        expected=sum((x*y if x>limit and flag else y+1)+x*x+(x!=y) for x,y in zip(aa,bb))&MASK
                        self.assertEqual(g(a,n,b,n,limit,flag,c.byref(s)),0)
                        self.assertEqual(s.value,expected)

    def test_masked_independent_selector_and_wrapping(self):
        # The predicate is a separate array; exercise every selectivity and
        # both unsigned wraparound and the remainder of an odd-sized loop.
        rng=random.Random(813)
        for n in (0,1,7,17,1027):
            a=[rng.getrandbits(64) for _ in range(n)]
            b=[rng.getrandbits(64) for _ in range(n)]
            aa=(U*n)(*a);bb=(U*n)(*b)
            for mask in ([0]*n,[1]*n,[i%8 for i in range(n)]):
                mm=(U*n)(*mask);expected=sum(x*y for x,y,z in zip(a,b,mask) if z==1)&MASK
                for name,lib in self.compilers.items():
                    with self.subTest(n=n,backend=name):
                        fn=call(lib,'masked',[c.POINTER(U),N,c.POINTER(U),N,c.POINTER(U),N,U,c.POINTER(U)])
                        out=U()
                        self.assertEqual(fn(aa,n,bb,n,mm,n,1,c.byref(out)),0)
                        self.assertEqual(out.value,expected)

    def test_auto_masked_ir_and_simple_map(self):
        path=self.d/'masked.ll';self.invoke('emit-ir',self.src,'-o',path)
        text=path.read_text()
        masked=text.split('@av_ir_leaf_masked',1)[1].split('}',1)[0]
        if __import__('platform').machine().lower() in ('aarch64','arm64'):
            self.assertIn('phi i64',masked)
            simple=text.split('@av_ir_leaf_simple_map',1)[1].split('}',1)[0]
            self.assertNotIn('<4 x i64>',simple)
            self.assertIn('getelementptr inbounds i64',simple)
            self.assertIn('add nuw i64',simple)
        fn=call(self.compilers['auto'],'simple_map',[c.POINTER(U),N,c.POINTER(U),N,c.POINTER(U),N])
        for n in (0,1,3,4,5,7,31,1031):
            aa=(U*n)(*[MASK-i for i in range(n)]);bb=(U*n)(*range(n));out=(U*n)()
            self.assertEqual(fn(aa,n,bb,n,out,n),0)
            self.assertEqual(list(out),[((x^y)*3)&MASK for x,y in zip(aa,bb)])

    def test_bool_map_and_external_alias_errors(self):
        for name,lib in self.compilers.items():
            f=call(lib,'bool_map',[c.POINTER(B),N,c.POINTER(B),N,c.POINTER(B),N])
            for n in (0,1,3,9,33):
                a=(B*n)(*[i%2==0 for i in range(n)]);b=(B*n)(*[i%3==0 for i in range(n)]);o=(B*n)()
                self.assertEqual(f(a,n,b,n,o,n),0)
                self.assertEqual(list(o),[x or not y for x,y in zip(a,b)])
                if n:
                    self.assertEqual(f(a,n,b,n,a,n),3)
                    self.assertEqual(f(None,n,b,n,o,n),1)
                    self.assertEqual(f(a,n,b,n-1,o,n),2)
                    self.assertEqual(f(a,n,b,n,o,n-1),2)

    def test_range_validation_and_private_leaf_symbols(self):
        for name,lib in self.compilers.items():
            f=call(lib,'mix',[c.POINTER(U),N,c.POINTER(U),N,U,c.POINTER(U),N])
            a=(U*1)(1);b=(U*1)(2);o=(U*1)()
            self.assertEqual(f(a,(1<<64)-1,b,(1<<64)-1,0,o,(1<<64)-1),4)
            if name!='C':
                with self.assertRaises(AttributeError):getattr(lib,'av_ir_leaf_mix')
    def test_strict_float_order_and_lazy_division(self):
        rng=random.Random(818)
        for n in (0,1,2,3,9,1031):
            aa=[rng.choice([1e16,-1e16,1.0,0.125,-0.5]) for _ in range(n)]
            bb=[rng.choice([0.0,-0.0,1.0,0.25,-2.0]) for _ in range(n)]
            a=(D*n)(*aa);b=(D*n)(*bb);out=(D*n)()
            expected=0.0
            for x,y in zip(aa,bb):expected+=x*y
            for lib in self.compilers.values():
                f=call(lib,'strict_dot',[c.POINTER(D),N,c.POINTER(D),N,c.POINTER(D)])
                o=D();self.assertEqual(f(a,n,b,n,c.byref(o)),0)
                self.assertEqual(struct.pack('d',o.value),struct.pack('d',expected))
                g=call(lib,'float_map',[c.POINTER(D),N,c.POINTER(D),N,D,c.POINTER(D),N])
                self.assertEqual(g(a,n,b,n,0.25,out,n),0)
                self.assertEqual([struct.pack('d',v) for v in out],[struct.pack('d',x/y+.25 if y!=0 else -x) for x,y in zip(aa,bb)])

    def test_parallel_reentrant_odd_lengths(self):
        lib=self.compilers['2'];g=call(lib,'combined',[c.POINTER(U),N,c.POINTER(U),N,U,B,c.POINTER(U)])
        def run(n):
            a=(U*n)(*([5]*n));b=(U*n)(*([7]*n));o=U()
            return g(a,n,b,n,1,True,c.byref(o))==0 and o.value==(61*n)&MASK
        with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
            self.assertTrue(all(pool.map(run,[262145,1048579])))

    def test_hybrid_and_option_guards(self):
        kernel=self.d/'hybrid_kernel.aev';kernel.write_text('kernel square_sum(a:u64[])->u64{return sum(a*a);}')
        source=self.d/'main.aev';source.write_text('let a=[2,3,4];print(square_sum(a));')
        exe=self.d/('hybrid.exe' if sys.platform=='win32' else 'hybrid')
        self.invoke('build',source,'--kernels',kernel,'--backend','llvm','-o',exe)
        p=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        self.assertEqual(p.returncode,0,p.stderr);self.assertEqual(p.stdout,'29\n')
        p=self.invoke('build',self.src,'--backend','llvm','--sanitize',ok=False)
        self.assertNotEqual(p.returncode,0);self.assertIn('sanitizer',p.stderr)
        p=self.invoke('build',source,'--backend','llvm',ok=False)
        self.assertNotEqual(p.returncode,0);self.assertIn('compute kernels',p.stderr)
        p=self.invoke('emit-ir',self.src,'--llvm-vector-width','3',ok=False)
        self.assertNotEqual(p.returncode,0)

    def test_auto_ir_and_wrapping_reduction_fusion(self):
        path=self.d/'automatic.ll';self.invoke('emit-ir',self.src,'-o',path)
        text=path.read_text()
        strict=text.split('@av_ir_leaf_strict_dot',1)[1].split('}',1)[0]
        self.assertIn('extractelement',strict)
        self.assertNotIn('fadd fast',strict)
        fused=text.split('@av_ir_leaf_fused',1)[1].split('}',1)[0]
        self.assertEqual(fused.split(')',1)[0].count('ptr noalias'),1)
        if __import__('platform').machine().lower() in ('amd64','x86_64'):
            mix=text.split('@av_ir_leaf_mix',1)[1].split('}',1)[0]
            self.assertIn('!nontemporal',mix);self.assertIn('fence seq_cst',mix)
        rng=random.Random(921)
        for n in (0,1,7,9,65,4097):
            a=[rng.getrandbits(64) for _ in range(n)];b=[rng.getrandbits(64) for _ in range(n)]
            aa=(U*n)(*a);bb=(U*n)(*b)
            expected=sum(x+x*y+y for x,y in zip(a,b))&MASK
            for lib in self.compilers.values():
                out=U();f=call(lib,'fused',[c.POINTER(U),N,c.POINTER(U),N,c.POINTER(U)])
                self.assertEqual(f(aa,n,bb,n,c.byref(out)),0);self.assertEqual(out.value,expected)

    def test_large_maps_misaligned_cache_lines_and_tails(self):
        # Single-worker streaming and four-worker boundary alignment. Every
        # element and the output guards are checked, including odd lengths.
        lib=self.compilers['auto']
        f=call(lib,'mix',[c.POINTER(U),N,c.POINTER(U),N,U,c.POINTER(U),N])
        for n,off in ((524289,1),(524295,3),(2100003,5)):
            a=(U*n)();b=(U*n)()
            c.memset(a,0x3a,n*8);c.memset(b,0x11,n*8)
            out=(U*(n+16))();c.memset(out,0xa5,c.sizeof(out))
            ptr=c.cast(c.byref(out,off*8),c.POINTER(U))
            expected=((a[0]^b[0])+9)&MASK
            self.assertEqual(f(a,n,b,n,0,ptr,n),0)
            self.assertEqual(c.string_at(ptr,n*8),struct.pack('=Q',expected)*n)
            self.assertEqual(c.string_at(out,off*8),b'\xa5'*(off*8))
            self.assertEqual(c.string_at(c.byref(out,(off+n)*8),(16-off)*8),b'\xa5'*((16-off)*8))
            self.assertEqual(f(a,n,b,n,0,a,n),3)

    def test_parallel_pool_repeated_concurrent_calls_and_unload(self):
        # Load the generated module in its own lease. Linux lazily starts a
        # reusable pool; multiple callers use separate outputs and can fall
        # back to ordinary workers. Releasing the DSO must join pool threads.
        path=self.d/('pool'+SUFFIX)
        self.invoke('build',self.src,'-o',path,'--backend','llvm','--threads','4')
        with NativeLibraries() as libs:
            lib=libs.load(path)
            fn=call(lib,'fused',[c.POINTER(U),N,c.POINTER(U),N,c.POINTER(U)])
            n=1048579;aa=(U*n)();bb=(U*n)();c.memset(aa,1,n*8);c.memset(bb,2,n*8)
            expected=(n*(aa[0]+aa[0]*bb[0]+bb[0]))&MASK
            def batch(_):
                for i in range(5):
                    out=U()
                    if fn(aa,n,bb,n,c.byref(out))!=0 or out.value!=expected:return False
                return True
            with concurrent.futures.ThreadPoolExecutor(max_workers=4) as exe:
                self.assertTrue(all(exe.map(batch,range(4))))
        path.unlink()  # DLL/DSO is no longer mapped; Windows permits removal.

    def test_auto_strict_order_large_cancellation(self):
        f=call(self.compilers['auto'],'strict_dot',[c.POINTER(D),N,c.POINTER(D),N,c.POINTER(D)])
        r=random.Random(45)
        for n in (1,2,3,4,5,7,8,9,65539):
            aa=[r.choice([1e16,-1e16,1.0,0.125,-0.5,-0.0]) for _ in range(n)]
            bb=[r.choice([1.0,-0.25,0.0,2.0]) for _ in range(n)]
            expected=0.0
            for a,b in zip(aa,bb):expected+=a*b
            out=D();self.assertEqual(f((D*n)(*aa),n,(D*n)(*bb),n,c.byref(out)),0)
            self.assertEqual(struct.pack('d',out.value),struct.pack('d',expected))

    def test_relaxed_vector_sum(self):
        out=self.d/('relaxed'+SUFFIX)
        self.invoke('build',self.src,'-o',out,'--backend','llvm','--llvm-vector-width','4','--fast-math','--threads','4')
        with NativeLibraries() as libs:
            lib=libs.load(out);f=call(lib,'float_reduce',[c.POINTER(D),N,c.POINTER(D)])
            for n in (0,1,3,7,1027):
                aa=[i*.03125 for i in range(n)];a=(D*n)(*aa);o=D()
                self.assertEqual(f(a,n,c.byref(o)),0)
                self.assertEqual(o.value,math.fsum(x+.125 for x in aa))

if __name__=='__main__':unittest.main()
