"""Composition, proof-driven indexing and allocation-free radix regression tests."""
import ctypes as c
import random
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from compiler_cmd import compiler_command
from native_library import NativeLibraries

ROOT=Path(__file__).resolve().parents[1]
SUFFIX='.dll' if sys.platform=='win32' else '.dylib' if sys.platform=='darwin' else '.so'
U=c.c_uint64
P=c.POINTER(U)
N=c.c_size_t
D=c.c_double
DP=c.POINTER(D)
MASK=(1<<64)-1

class OptimizingCompiler(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.d=Path(self.temp.name)
    def invoke(self,*args,ok=True):
        p=subprocess.run([*compiler_command(),*map(str,args)],capture_output=True,text=True,timeout=180)
        if ok:self.assertEqual(p.returncode,0,p.stderr)
        return p
    def source(self,name,code):
        p=self.d/name;p.write_text(code,encoding='utf-8');return p
    def test_composed_maps_c_and_llvm(self):
        src=self.source('compose.aev',(ROOT/'examples/composed_kernels.aev').read_text()+'''
kernel scaled(a:f64[],factor:f64)->f64[] => a*factor
kernel gated(a:f64[],mask:bool[])->f64[] => select(mask,a,0.0)
kernel positive(a:f64[])->bool[] => a>0.0
kernel ordered(a:f64[],factor:f64)->f64 => sum(gated(scaled(a,factor),positive(a)))
''')
        rng=random.Random(826)
        with NativeLibraries() as libs:
            for backend in ('c','llvm'):
                binary=self.d/(backend+SUFFIX)
                self.invoke('build',src,'-o',binary,'--backend',backend,'--threads','4')
                lib=libs.load(binary)
                total=lib.av_region_revenue
                total.argtypes=[P,N,P,N,P,N,U,P];total.restype=c.c_int
                values=lib.av_region_values
                values.argtypes=[P,N,P,N,P,N,U,P,N];values.restype=c.c_int
                ordered=lib.av_ordered
                ordered.argtypes=[DP,N,D,DP];ordered.restype=c.c_int
                for n in (0,1,7,9,65,262149):
                    a=[rng.getrandbits(64) for _ in range(n)]
                    b=[rng.randrange(1,9) for _ in range(n)]
                    r=[i%5 for i in range(n)]
                    aa=(U*n)(*a);bb=(U*n)(*b);rr=(U*n)(*r)
                    expected=[(x*y)&MASK if z==2 else 0 for x,y,z in zip(a,b,r)]
                    out=U(99);buf=(U*(n+2))();buf[0]=1;buf[n+1]=2
                    self.assertEqual(total(aa,n,bb,n,rr,n,2,c.byref(out)),0)
                    self.assertEqual(out.value,sum(expected)&MASK)
                    self.assertEqual(values(aa,n,bb,n,rr,n,2,c.cast(c.byref(buf,8),P),n),0)
                    self.assertEqual(list(buf),[1]+expected+[2])
                    if n:
                        self.assertNotEqual(total(aa,n,bb,n-1,rr,n,2,c.byref(out)),0)
                data=[1e16,-2.0,1.0,1.0,-1e16,0.0,0.125,7.0]
                for n in range(len(data)+1):
                    a=(D*n)(*data[:n]);out=D();expected=0.0
                    for x in data[:n]:expected+=x*0.5 if x>0 else 0.0
                    self.assertEqual(ordered(a,n,0.5,c.byref(out)),0)
                    self.assertEqual(struct.pack('=d',out.value),struct.pack('=d',expected))
        ir=self.d/'all.ll';self.invoke('emit-ir',src,'-o',ir)
        leaf=ir.read_text().split('@av_ir_leaf_region_revenue',1)[1].split('}',1)[0]
        self.assertNotIn('call void @av_ir_leaf_',leaf)
    def test_invalid_composition(self):
        prefix='kernel map(a:u64[],x:u64)->u64[] => a+x\n'
        invalid=[
            prefix+'kernel f(a:u64[])->u64[] => map(a,a)',
            prefix+'kernel f(a:u64[])->u64[] => map(a,1,2)',
            prefix+'kernel f(a:u64[])->u64[] => map(a)',
            prefix+'kernel f(a:f64[])->u64[] => map(a,1)',
            prefix+'kernel f(a:u64[])->u64[] => map(a,sum(a))',
            'kernel reduce(a:u64[])->u64 => sum(a)\nkernel f(a:u64[])->u64 => reduce(a)',
            'kernel f(a:u64[])->u64[] => f(a)',
            'kernel f(a:u64[])->u64[] => later(a)\nkernel later(a:u64[])->u64[] => a',
        ]
        for code in invalid:
            p=self.source('bad.aev',code+'\n')
            self.assertNotEqual(self.invoke('check',p,ok=False).returncode,0,code)
    def test_proven_indexing_and_fallback_checks(self):
        program=self.source('indices.aev','''
fn scan(a:u64s)->u64 {
    var total=0
    for i in 1..len(a) by 2 {
        a[i]+=3
        total+=a[i]
    }
    return total
}
fn checked(a:u64s,i:u64)->u64 {
    return a[i]
}
fn main()->void {
    let a=[10,20,30,40,50]
    assert(scan(a)==66)
    assert(a[1]==23 && a[3]==43)
    let f=[1.0,2.0,3.0]
    for i in range(len(f)) { f[i]=f[i]*2.0 }
    assert(sum(f)==12.0)
    var changing=[0,1,2]
    for i in 0..len(changing) {
        if i==1 { changing=[4] }
        assert(changing[i]==i)
    }
}
''')
        out=self.d/'indices.c';self.invoke('emit',program,'-o',out)
        generated=out.read_text()
        # The proven function contains direct loads and stores, but an
        # arbitrary argument and mutable descriptor retain their checks.
        scan=generated.split('uint64_t avg_scan(',2)[2].split('uint64_t avg_checked(',1)[0]
        self.assertIn('.data[',scan);self.assertNotIn('av_get_u64(',scan);self.assertNotIn('av_set_u64(',scan)
        self.assertIn('av_get_u64(',generated)
        r=self.invoke('run',program,ok=False)
        self.assertNotEqual(r.returncode,0);self.assertIn('array index out of bounds',r.stderr)
        for body in ('let a=[0,1];for i in 0..len(a){print(a[i+1]);}',
                     'let a=[0,1];let b=[1];for i in 0..len(a){print(b[i]);}'):
            p=self.source('guard.aev',body+'\n');r=self.invoke('run',p,ok=False)
            self.assertIn('array index out of bounds',r.stderr)
    def test_text_overwrite_and_repeat(self):
        src=self.source('text.aev','''let live=memory_live()
for n in [0,1,2,3,7,8,9,1023,32769] {
    let repeated=str_repeat("Abcd!",n)
    assert(len(repeated)==5*n)
    assert(str_replace(repeated,"Abcd!","")=="")
    if n>0 {assert(str_slice(repeated,5*n-5,5)=="Abcd!")}
}
assert(str_repeat("",1000)=="")
assert(str_repeat("x",8193)==str_repeat("xx",4096)+"x")
assert(str_replace("ababa","a","z")=="zbzbz")
assert(str_replace("ababa","a","a")=="ababa")
assert(str_replace("abc","q","x")=="abc")
assert(str_replace("","a","b")=="")
assert(str_replace("ababa","a","xyz")=="xyzbxyzbxyz")
assert(str_replace("abc","b","")=="ac")
assert(str_slice("abcdef",3,0)=="")
assert(path_join("abc","def")=="abc/def")
assert(memory_live()==live)
''')
        self.invoke('run',src,'--release')
    def test_radix_large_unsigned_arrays(self):
        p=self.source('sort.aev','''
fn select_dummy(x:u64)->u64 {
    if x%2==0 {return 0}
    return 18446744073709551615
}
fn main()->void {
let n=parse_u64(arg(1))
let mode=parse_u64(arg(2))
let a=array_u64(n)
var state=1234567
for i in 0..len(a) {
    state=state*6364136223846793005+1
    if mode==0 {a[i]=state}
    else if mode==1 {a[i]=state%7}
    else if mode==2 {a[i]=i}
    else if mode==3 {a[i]=n-i}
    else if mode==4 {a[i]=18446744073709551615}
    else if mode==5 {a[i]=18446744073709551360+(state%256)}
    else if mode==7 {a[i]=18446744073709551615-((state%256)*256)}
    else { a[i]=select_dummy(i) }
}
let live=memory_live()
sort(a)
assert(memory_live()==live)
for value in a { print(value) }
}
''')
        exe=self.d/('sort.exe' if sys.platform=='win32' else 'sort')
        self.invoke('build',p,'-o',exe,'--release')
        for n in (1023,1024,1025,8193,70001):
            for mode in range(8):
                state=1234567;expected=[]
                for i in range(n):
                    state=(state*6364136223846793005+1)&MASK
                    expected.append([state,state%7,i,n-i,MASK,MASK-255+(state%256),MASK if i%2 else 0,MASK-((state%256)*256)][mode])
                r=subprocess.run([str(exe),str(n),str(mode)],capture_output=True,text=True,timeout=40)
                self.assertEqual(r.returncode,0,r.stderr)
                self.assertEqual(list(map(int,r.stdout.split())),sorted(expected),(n,mode))

if __name__=='__main__':unittest.main()
