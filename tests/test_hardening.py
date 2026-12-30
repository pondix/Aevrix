import os,sys,subprocess,tempfile,random,unittest,ctypes as c,concurrent.futures,math
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command
from native_library import NativeLibraries
from aevrix.compiler import Parser,CompileError,generate,lex
from aevrix.general import GeneralParser

class HardeningTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory();cls.d=Path(cls.tmp.name);cls.libs=NativeLibraries()
        cls.suffix='.dll' if sys.platform=='win32' else '.dylib' if sys.platform=='darwin' else '.so'
    @classmethod
    def tearDownClass(cls):cls.libs.close();cls.tmp.cleanup()
    def build(self,src,name='hardening',options=()):
        source=self.d/(name+'.aev');exe=self.d/(name+('.exe' if sys.platform=='win32' else ''));source.write_text(src)
        p=subprocess.run([*compiler_command(),'build',str(source),'-o',str(exe),*options],capture_output=True,text=True,timeout=60)
        self.assertEqual(p.returncode,0,p.stderr);return exe
    def run_program(self,src,env=None,args=(),name='hardening'):
        exe=self.build(src,name)
        return subprocess.run([str(exe),*map(str,args)],env={**os.environ,**(env or {})},capture_output=True,text=True,timeout=15)
    def output(self,src,expected,env=None):
        p=self.run_program(src,env);self.assertEqual(p.returncode,0,p.stderr);self.assertEqual(p.stdout,expected)
    def test_scoped_reclamation(self):
        self.output('''fn main()->void{
            for(i in range(0,20000)){
                let xs=array_u64(128);
                xs[1]=i;
                let s=concat("value ",to_str(xs[1]));
                if(i==99){continue;}
                if(i==19999){break;}
            }
            print(memory_live());
            print(memory_peak()<10000);
        }''','0\ntrue\n',{'AEVRIX_MEMORY_LIMIT':'8192'})
    def test_alias_return_and_reassign(self):
        self.output('''fn make()->str{let s=concat("a","b");return s;}
        fn echo(s:str)->str{return s;}
        fn make_array()->u64s{let a=array_u64(2);a[1]=7;return a;}
        fn main()->void{
            if(true){
                var s=make(); let t=echo(s); s=concat(s,"c"); s=s; print(t); print(s);
                var a=make_array();let b=a;a=array_u64(2);a[1]=9;a=a;print(b[1]);print(a[1]);
            }
            print(memory_live());
        }''','ab\nabc\n7\n9\n0\n')
    def test_managed_temporaries_shortcircuit(self):
        self.output('''fn s()->str{return concat("x","y");}
        fn main()->void{
            print(s()=="xy" && s()=="xy");
            print(true || s()=="no");
            print(s()=="no" || s()=="xy");
            print(memory_live());
        }''','true\ntrue\ntrue\n0\n')
    def test_nested_loop_cleanup(self):
        self.output('''fn main()->void{
        for(i in range(0,3)){let outer=concat("x","y");
            for(j in range(0,3)){let inner=concat(outer,"z");
                if(j==0){continue;}else{break;}
            }
            print(outer);
        }
        print(memory_live());}''','xy\nxy\nxy\n0\n')
    def test_early_return_reclamation(self):
        self.output('''fn f(n:u64)->str{let x=concat("a","b");while(true){let y=concat(x,"c");if(n==1){return y;}else{return x;}}return "unreachable";}
        fn main()->void{print(f(1));print(f(2));print(memory_live());}''','abc\nab\n0\n')
    def test_recursive_limit(self):
        p=self.run_program('fn f(n:u64)->u64{if(n==0){return 0;}else{return f(n-1);}}fn main()->void{print(f(200));}',{'AEVRIX_MAX_CALL_DEPTH':'20'})
        self.assertNotEqual(p.returncode,0);self.assertIn('call depth',p.stderr)
    def test_range_boundary(self):
        self.output('fn main()->void{var n=0;for(i in range(18446744073709551614,18446744073709551615)){n=n+1;}for(j in range(5,2)){n=n+1;}print(n);}','1\n')
    def test_bitwise_defined_shifts(self):
        self.output('fn main()->void{print((1 << 64) | 2);print(16 >> 66);print(~0);print(3 ^ 1);print(7 & 2);}','3\n4\n18446744073709551615\n2\n2\n')
    def test_direct_array_failure(self):
        p=self.run_program('fn main()->void{let a=array_u64(1);a[1]=2;}')
        self.assertNotEqual(p.returncode,0);self.assertIn('out of bounds',p.stderr)
    def test_sqlite_transaction_and_leases(self):
        self.output('''fn main()->void{
          if(true){
            let db=sqlite_open(":memory:");let alias=db;
            let made=sqlite_exec0(db,"CREATE TABLE test (v TEXT)");
            sqlite_begin(db);let n=sqlite_exec(db,"INSERT INTO test VALUES (?)","safe");sqlite_commit(db);
            sqlite_begin(alias);let m=sqlite_exec(alias,"INSERT INTO test VALUES (?)","discard");sqlite_rollback(alias);
            print(sqlite_scalar0(db,"SELECT COUNT(*) FROM test"));
            print(sqlite_scalar(alias,"SELECT v FROM test WHERE v = ?","safe"));
          }
          print(memory_live());
        }''','1\nsafe\n0\n')
    def test_sqlite_scope_rollback(self):
        src='''fn main()->void{let db=sqlite_open(arg(1));let n=sqlite_exec0(db,"CREATE TABLE IF NOT EXISTS t (v TEXT)");
        if(true){let cx=sqlite_open(arg(1));sqlite_begin(cx);let x=sqlite_exec(cx,"INSERT INTO t VALUES (?)","discard");}
        print(sqlite_scalar0(db,"SELECT COUNT(*) FROM t"));}'''
        p=self.run_program(src,args=(self.d/'rollback.sqlite',))
        self.assertEqual(p.returncode,0,p.stderr);self.assertEqual(p.stdout,'0\n')
    def test_sqlite_parameter_and_null_errors(self):
        for sql in ('SELECT NULL','SELECT X\'6162\'','SELECT 1; SELECT 2'):
            with self.subTest(sql=sql):
                import json
                src='fn main()->void{let db=sqlite_open(":memory:");print(sqlite_scalar0(db,'+json.dumps(sql)+'));}'
                p=self.run_program(src)
                self.assertNotEqual(p.returncode,0)
    def test_bridge_memory_and_timeout(self):
        helper=self.d/'stub2.py';helper.write_text('import sys,time\nfor _ in range(6):\n n=int(sys.stdin.buffer.readline());sys.stdin.buffer.read(n)\nsys.stdout.buffer.write(b"OK\\nvalue")\n')
        p=self.run_program('fn main()->void{for(i in range(0,20)){let s=db_scalar0("odbc","x","q");}print(memory_live());}',{'AEVRIX_DB_BRIDGE':str(helper),'AEVRIX_PYTHON':sys.executable})
        self.assertEqual(p.returncode,0,p.stderr);self.assertEqual(p.stdout,'0\n')
        helper.write_text('import time;time.sleep(10)\n')
        p=self.run_program('fn main()->void{print(db_scalar0("odbc","x","q"));}',{'AEVRIX_DB_BRIDGE':str(helper),'AEVRIX_PYTHON':sys.executable,'AEVRIX_DB_TIMEOUT_MS':'80'})
        self.assertNotEqual(p.returncode,0);self.assertIn('bridge failed',p.stderr)
    def test_kernel_dag_cse_and_limit(self):
        source='kernel f(v:u64[])->u64{let a=v*v;let b=a+a;return sum(b)+sum(a);}'
        code,_=generate(Parser(source).parse())
        self.assertEqual(code.count('p0[i] * p0[i]'),1)
        source='kernel f(v:u64[])->u64 {let a0=select(v==0,v,v);'+''.join(f'let a{i}=select(v==0,a{i-1},a{i-1});' for i in range(1,24))+'return sum(a23);}'
        # Shared eager select nodes may be materialized; either compact output
        # or controlled compile rejection is valid, never exponential output.
        try:
            code,_=generate(Parser(source).parse());self.assertLess(len(code),16*1024*1024)
        except CompileError:pass
    def test_source_limit(self):
        with self.assertRaises(CompileError):lex(' '* (2*1024*1024+1))
    def test_malformed_fuzz(self):
        rng=random.Random(831);tokens=['fn','kernel','let','return','main','{','}','(',')','0','x',';','+', '->', 'u64','[',']','"abc"','if','else','::','@']
        for _ in range(1200):
            src=' '.join(rng.choices(tokens,k=rng.randint(0,35)))
            for parser in (Parser,GeneralParser):
                try:parser(src).parse()
                except (CompileError,ValueError,RecursionError):pass
    def test_relaxed_parallel_dot_and_concurrent_kernel(self):
        libp=self.d/('relax'+self.suffix)
        subprocess.run([*compiler_command(),'build',str(ROOT/'examples/analytics.aev'),'-o',str(libp),'--threads','4','--fast-math'],check=True,capture_output=True,timeout=60)
        lib=self.libs.load(libp);D=c.c_double;N=c.c_size_t;U=c.c_uint64;P=c.POINTER(D)
        dot=lib.av_dot;dot.argtypes=[P,N,P,N,P];dot.restype=c.c_int
        n=1048581;a=(D*n)(*([0.125]*n));b=(D*n)(*([3.0]*n))
        def task(_):
            out=D();rc=dot(a,n,b,n,c.byref(out));return rc,out.value
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            values=list(pool.map(task,range(8)))
        for rc,v in values:self.assertEqual(rc,0);self.assertAlmostEqual(v,n*0.375,places=7)
    def test_kernel_random_differential(self):
        libp=self.d/('mixed'+self.suffix)
        subprocess.run([*compiler_command(),'build',str(ROOT/'examples/analytics.aev'),'-o',str(libp)],check=True,capture_output=True,timeout=60)
        lib=self.libs.load(libp);U=c.c_uint64;N=c.c_size_t;P=c.POINTER(U);f=lib.av_mix_hash;f.argtypes=[P,N,P];f.restype=c.c_int
        rng=random.Random(55);mask=2**64-1
        def mix(a):
            b=((a^(a>>33))*18397679294719823053)&mask
            d=((b^(b>>33))*14181476777654086739)&mask
            return d^(d>>33)
        for n in [0,1,7,32,63,1000,10003]:
            nums=[rng.getrandbits(64) for _ in range(n)];a=(U*n)(*nums);out=U()
            self.assertEqual(f(a,n,c.byref(out)),0);self.assertEqual(out.value,sum(map(mix,nums))&mask)
if __name__=='__main__':unittest.main()
