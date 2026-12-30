"""Semantic and safety checks for the native hot-path optimizations."""
import os,random,subprocess,sys,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command

class PerformanceUpgradeTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.d=Path(self.tmp.name)
    def build(self,source,options=()):
        p=self.d/'case.aev';p.write_text(source)
        exe=self.d/('case.exe' if sys.platform=='win32' else 'case')
        r=subprocess.run([*compiler_command(),'build',str(p),'-o',str(exe),*options],capture_output=True,text=True,timeout=60)
        self.assertEqual(r.returncode,0,r.stderr)
        return exe
    def run_case(self,source,args=(),env=None,options=()):
        exe=self.build(source,options)
        return subprocess.run([str(exe),*args],capture_output=True,text=True,timeout=30,env={**os.environ,**(env or {})})
    def test_integer_inline_boundaries(self):
        r=self.run_case('fn main()->void{let n=18446744073709551615;print(n/3);print(n%3);print(bit_count(n));print(bit_clz(0));print(bit_ctz(0));print(bit_ctz(8));}')
        self.assertEqual(r.returncode,0,r.stderr)
        self.assertEqual(r.stdout,'6148914691236517205\n0\n64\n64\n64\n3\n')
    def test_inline_division_zero(self):
        for op in ('/','%'):
            r=self.run_case('fn main()->void{print(1'+op+'parse_u64(arg(1)));}',('0',))
            self.assertNotEqual(r.returncode,0);self.assertIn('division by zero',r.stderr)
    def test_inlined_depth_accounting(self):
        exe=self.build('fn f(n:u64)->u64{if(n==0){return 1;}else{return f(n-1)+1;}}fn main()->void{for(i in range(0,100)){print(f(2));}}')
        for limit,expected in [('4',0),('3',1)]:
            p=subprocess.run([str(exe)],capture_output=True,text=True,env={**os.environ,'AEVRIX_MAX_CALL_DEPTH':limit},timeout=30)
            self.assertEqual(p.returncode,expected,p.stderr)
            if expected==0:self.assertEqual(p.stdout,'3\n'*100)
            elif expected:self.assertIn('call depth',p.stderr)
    def test_specialized_sort_against_python(self):
        # Exercise empty, small, reverse, all equal, duplicate-heavy and random arrays;
        # verify every output element, including the entire u64 range.
        exe=self.build('''fn main()->void{
            let n=parse_u64(arg(1));let a=array_u64(n);
            for(i in range(0,n)){a[i]=parse_u64(arg(i+2));}
            sort_u64(a);for(i in range(0,n)){print(a[i]);}
        }''')
        rng=random.Random(137);mask=(1<<64)-1
        cases=[[],[1],[mask,0],[7]*257,list(range(256)),list(range(255,-1,-1)),
               [i%7 for i in range(512)],[rng.getrandbits(64) for _ in range(257)],
               [rng.randrange(4) for _ in range(513)],[mask if i%2 else 0 for i in range(513)],
               list(range(256))+list(range(256,-1,-1))]
        for a in cases:
            r=subprocess.run([str(exe),str(len(a)),*map(str,a)],capture_output=True,text=True,timeout=15)
            self.assertEqual(r.returncode,0,r.stderr);self.assertEqual(list(map(int,r.stdout.split())),sorted(a))
    def test_minimal_and_transitive_runtime(self):
        # JSON parsing requires stdlib and core; non-use of optional modules
        # must never cause a missing symbol in any supported program.
        r=self.run_case('fn main()->void{print(42);}')
        self.assertEqual(r.returncode,0,r.stderr);self.assertEqual(r.stdout,'42\n')
        r=self.run_case('fn main()->void{let a=json_f64_array("[1.5,2.5]");print(sum_f64(a));}')
        self.assertEqual(r.returncode,0,r.stderr);self.assertEqual(r.stdout,'4\n')
if __name__=='__main__':unittest.main()
