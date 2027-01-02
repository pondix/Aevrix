"""Portable correctness and native lifetime tests for adaptive performance paths."""
import ctypes as c
import concurrent.futures
import random
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from compiler_cmd import compiler_command
from native_library import NativeLibraries

U=c.c_uint64
D=c.c_double
N=c.c_size_t
P=c.POINTER(U)
DP=c.POINTER(D)
MASK=(1<<64)-1
SUFFIX='.dll' if sys.platform=='win32' else '.dylib' if sys.platform=='darwin' else '.so'
KERNEL='''
kernel hash_sum(a:u64[])->u64 {
    let v=(a^(a>>33))*18397679294719823053;
    return sum((v^(v>>17))*14181476777654086739);
}
kernel reduce_pair(a:u64[],b:u64[])->u64 { return sum(a*b)^sum(b*b); }
kernel sum_all(a:u64[])->u64 { return sum(a); }
kernel transform(a:u64[],b:u64[])->u64[] { return (a^b)*3; }
kernel transform_f(a:f64[])->f64[] { return a*2.0+1.0; }
kernel strict_dot(a:f64[],b:f64[])->f64 { return sum(a*b); }
'''
class AdaptivePerformance(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.d=Path(self.tmp.name);self.src=self.d/'kernels.aev';self.src.write_text(KERNEL)
    def compiler(self,*args,ok=True):
        p=subprocess.run([*compiler_command(),*map(str,args)],capture_output=True,text=True,timeout=180)
        if ok:self.assertEqual(p.returncode,0,p.stderr)
        return p
    def lib(self,libs,name,*flags):
        p=self.d/(name+SUFFIX);self.compiler('build',self.src,'-o',p,*flags);return libs.load(p)
    def function(self,lib,name,args):
        f=getattr(lib,'av_'+name);f.argtypes=args;f.restype=c.c_int;return f
    def test_explicit_scalar_unroll_and_exact_tails(self):
        ir=self.d/'u.ll';self.compiler('emit-ir',self.src,'--llvm-unroll','4','-o',ir)
        s=ir.read_text();leaf=s.split('@av_ir_leaf_hash_sum',1)[1].split('}',1)[0]
        self.assertIn('!llvm.loop',leaf);self.assertIn('u3 = alloca i64',leaf)
        strict=s.split('@av_ir_leaf_strict_dot',1)[1].split('}',1)[0]
        self.assertNotIn('u3 = alloca i64',strict)
        self.assertNotEqual(self.compiler('build',self.src,'--backend','llvm','--llvm-unroll','4','--llvm-vector-width','2','-o',self.d/'invalid',ok=False).returncode,0)
        rng=random.Random(878)
        with NativeLibraries() as libs:
            for width in ('1','2','4','8'):
                lib=self.lib(libs,'u'+width,'--backend','llvm','--llvm-unroll',width)
                hashfn=self.function(lib,'hash_sum',[P,N,P])
                pair=self.function(lib,'reduce_pair',[P,N,P,N,P])
                dot=self.function(lib,'strict_dot',[DP,N,DP,N,DP])
                for n in (0,1,2,3,4,7,8,9,17,65,1031):
                    aa=[rng.getrandbits(64) for _ in range(n)];bb=[rng.getrandbits(64) for _ in range(n)]
                    a=(U*n)(*aa);b=(U*n)(*bb);out=U()
                    def h(x):
                        v=((x^(x>>33))*18397679294719823053)&MASK
                        return ((v^(v>>17))*14181476777654086739)&MASK
                    self.assertEqual(hashfn(a,n,c.byref(out)),0)
                    self.assertEqual(out.value,sum(map(h,aa))&MASK)
                    self.assertEqual(pair(a,n,b,n,c.byref(out)),0)
                    self.assertEqual(out.value,(sum(x*y for x,y in zip(aa,bb))&MASK)^(sum(y*y for y in bb)&MASK))
                    fa=[rng.choice([1e16,-1e16,1.0,0.125]) for _ in range(n)];fb=[1.0]*n
                    expected=0.0
                    for x in fa:expected+=x
                    d=D();self.assertEqual(dot((D*n)(*fa),n,(D*n)(*fb),n,c.byref(d)),0)
                    self.assertEqual(struct.pack('d',d.value),struct.pack('d',expected))
    def test_worker_limit_grows_and_shrinks(self):
        emitted=self.d/'kernel.c';self.compiler('emit',self.src,'--threads','6','-o',emitted)
        code=emitted.read_text()
        self.assertIn('size_t active=n0/AV_MIN_WORKER_ROWS;',code)
        self.assertIn('if(active>6u) active=6u;',code)
        self.assertIn('if (active >= 4u)',code)
        self.assertIn('if (active >= 6u)',code)
        fixed=self.d/'fixed.c';self.compiler('emit',self.src,'--threads','4','-o',fixed)
        self.assertIn('if (n0 >= 4u * AV_MIN_WORKER_ROWS)',fixed.read_text())
        self.assertNotIn('size_t active=n0/AV_MIN_WORKER_ROWS',fixed.read_text())
        # Native platforms have different minimum chunk lengths. Exercise
        # exact transition boundaries, growth, shrink, reuse and concurrent calls.
        unit=65536 if sys.platform in ('darwin','win32') else 262144
        lengths=[unit*4-1,unit*4,unit*5+1,unit*6+3,unit*4+5,unit*5-1,1,0]
        size=max(lengths);a=(U*size)();b=(U*size)()
        c.memset(a,0xfe,size*8);c.memset(b,0x33,size*8)
        x=a[0];y=b[0];v=((x^y)*3)&MASK
        with NativeLibraries() as libs:
            for backend in ('c','llvm'):
                lib=self.lib(libs,backend,'--backend',backend,'--threads','6')
                total=self.function(lib,'sum_all',[P,N,P]);transform=self.function(lib,'transform',[P,N,P,N,P,N])
                def batch(n):
                    out=U();self.assertEqual(total(a,n,c.byref(out)),0)
                    self.assertEqual(out.value,(n*x)&MASK)
                    buf=(U*(n+2))();buf[0]=123;buf[n+1]=456
                    p=c.cast(c.byref(buf,8),P)
                    self.assertEqual(transform(a,n,b,n,p,n),0)
                    self.assertEqual(buf[0],123);self.assertEqual(buf[n+1],456)
                    self.assertEqual(c.string_at(p,n*8),struct.pack('=Q',v)*n)
                for n in lengths:batch(n)
                with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
                    list(pool.map(batch,[unit*6+3,unit*4+1,unit*5+1,unit*5+5]))
    def test_overwrite_allocations_are_not_observable(self):
        program=self.d/'app.aev';program.write_text('''
let baseline=memory_live()
for i in 0..64 {
    let zero=array_u64(64)
    let fzero=array_f64(64)
    assert(sum(zero)==0)
    assert(sum(fzero)==0.0)
    let a=[i,i+1,i+2,i+3]
    let copy=clone(a)
    let segment=slice(a,1,2)
    assert(copy[3]==i+3)
    assert(segment[0]==i+1)
    assert(segment[1]==i+2)
    let mapped=transform(a,copy)
    assert(sum(mapped)==0)
    let fp=[1.0,2.0,3.0]
    let fc=clone(fp)
    let fs=slice(fc,1,2)
    assert(fs[0]==2.0)
    let fm=transform_f(fs)
    assert(fm[0]==5.0)
    assert(fm[1]==7.0)
    let empty=transform(array_u64(0),array_u64(0))
    assert(len(empty)==0)
}
assert(memory_live()==baseline)
print("ok")
''')
        for backend in ('c','llvm'):
            p=self.compiler('run',program,'--kernels',self.src,'--backend',backend,'--threads','4')
            self.assertEqual(p.stdout,'ok\n')
