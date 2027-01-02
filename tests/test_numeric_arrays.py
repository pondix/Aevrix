"""Typed sorting, binary search boundaries and fail-closed nonfinite checks."""
import random,subprocess,tempfile,unittest
from pathlib import Path
from compiler_cmd import compiler_command

class NumericArrays(unittest.TestCase):
    def run_code(self,code,extra=()):
        with tempfile.TemporaryDirectory() as name:
            src=Path(name)/'sort.aev';src.write_text(code,encoding='utf-8')
            return subprocess.run([*compiler_command(),'run',str(src),*extra],capture_output=True,text=True,timeout=120)
    def test_f64_sort_against_independent_reference(self):
        rng=random.Random(826)
        cases=[[],[1.0],[-1.0,0.0,-0.0,1.0],list(map(float,range(32))),list(map(float,range(32,-1,-1))),[2.5]*65]
        cases.extend([rng.randint(-128,128)/4 for _ in range(n)] for n in (23,24,25,127,1027))
        def literal(values):return '['+','.join(repr(x) for x in values)+']'
        code=[]
        for vals in cases:
            if not vals:code.append('if true { let a=array_f64(0); sort_f64(a); assert(len(a)==0) }')
            else:code.append('if true { let a='+literal(vals)+'; let expected='+literal(sorted(vals))+'; sort_f64(a); for i in 0..len(a) { assert(a[i]==expected[i]) } }')
        p=self.run_code('\n'.join(code)+'\nprint(memory_live())\n')
        self.assertEqual(p.returncode,0,p.stderr);self.assertEqual(p.stdout,'0\n')
    def test_lower_upper_bounds(self):
        p=self.run_code('''let a=[1,2,2,2,5,18446744073709551615]
assert(lower_bound_u64(a,0)==0)
assert(lower_bound_u64(a,2)==1)
assert(upper_bound_u64(a,2)==4)
assert(lower_bound_u64(a,4)==4)
assert(upper_bound_u64(a,18446744073709551615)==6)
assert(lower_bound_u64(array_u64(0),0)==0)
assert(upper_bound_u64(array_u64(0),0)==0)
assert(search_u64(a,2)==1)
assert(search_u64(a,3)==18446744073709551615)
print("ok")''')
        self.assertEqual(p.returncode,0,p.stderr);self.assertEqual(p.stdout,'ok\n')
    def test_nonfinite_sort_rejected(self):
        for flags in ((),('--fast-math',)):
            p=self.run_code('let a=[1.0,math_exp(1000.0)]\nsort_f64(a)\n',flags)
            self.assertNotEqual(p.returncode,0)
            self.assertIn('sort requires finite values',p.stderr)
