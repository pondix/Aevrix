"""New syntax uses the existing checked native lowering, not a dynamic interpreter."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command

class StreamlinedSyntax(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.compiler=compiler_command()
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.root=Path(tmp.name)
    def source(self,text,name='main.aev'):
        f=self.root/name;f.parent.mkdir(parents=True,exist_ok=True);f.write_text(text,encoding='utf-8');return f
    def cmd(self,*args):
        return subprocess.run([*self.compiler,*map(str,args)],capture_output=True,text=True,timeout=60)
    def run_code(self,text,expected):
        p=self.cmd('run',self.source(text),'--release')
        self.assertEqual((p.returncode,p.stdout),(0,expected),p.stderr)
    def test_expression_functions_and_default_unsigned_parameters(self):
        self.run_code('fn square(x) => x*x\nfn add(a,b) => a+b\nprint(add(square(3),4))\n','13\n')
    def test_explicit_types_and_void_expression(self):
        self.run_code('fn label(x: str) -> str => x+"!"\nfn greet(x: str) -> void => print(label(x))\nfn half(x:f64) -> f64 => x/2.0\ngreet("Hello")\nprint(half(5.0))','Hello!\n2.5\n')
    def test_multiline_expression_and_same_line_semicolon(self):
        self.run_code('fn add(a,b) => (a +\n b)\nfn twice(x) => x*2; print(twice(add(2,3)))','10\n')
    def test_imports_and_generic_expression_body(self):
        self.source('fn twice[T](x:T) -> T => x+x\nfn wrap(x) => twice[u64](x)','lib/math.aev')
        self.run_code('import "lib/math.aev"\nprint(wrap(21))','42\n')
    def test_mutable_short_declaration_ownership(self):
        self.run_code('fn demo() {\ntext := "a"+"b"\ntext += "c"\nprint(text)\n}\ndemo()\nprint(memory_live())','abc\n0\n')
    def test_numeric_range_and_step(self):
        self.run_code('total := 0\nfor i in 1..5 { total += i }\nprint(total)\nfor i in 0..7 by 2 { print(i) }\nfor i in 3..3 { print(999) }','10\n0\n2\n4\n6\n')
    def test_range_overflow_and_zero_step(self):
        self.run_code('for i in 18446744073709551613..18446744073709551615 by 3 { print(i) }','18446744073709551613\n')
        p=self.cmd('run',self.source('for i in 1..9 by 0 { print(i) }'))
        self.assertNotEqual(p.returncode,0);self.assertIn('range step must be positive',p.stderr)
    def test_task_expression_body(self):
        self.run_code('task square(n) => n*n\nlet job=spawn(square,9)\nprint(await(job))','81\n')
    def test_invalid_syntax_remains_checked(self):
        for text in ('x := 1\nx := 2','x = 2','x := 1\nx = 2.0','fn f() => "wrong"\nprint(f())',
                     'fn f(x) =>\nprint(1)','fn f(x) => (x+1\nprint(f(2))','for i in 0..2.0 {print(i)}','for i in 0..3 by 1.0 {print(i)}',
                     'fn f(a,a) => a\nprint(f(1,2))','fn f(x) => x*x print(1)'):
            with self.subTest(text=text):
                self.assertNotEqual(self.cmd('check',self.source(text)).returncode,0)
    def test_general_sugar_has_identical_c(self):
        short='fn square(x) => x*x\ntotal := 0\nfor i in 1..5 by 2 { total += square(i) }\nprint(total)'
        long='fn square(x:u64) -> u64 { return x*x; }\nvar total=0\nfor i in range(1,5,2) { total += square(i) }\nprint(total)'
        for idx,text in enumerate((short,long)):
            p=self.cmd('emit',self.source(text),'-o',self.root/f'p{idx}.c')
            self.assertEqual(p.returncode,0,p.stderr)
        self.assertEqual((self.root/'p0.c').read_bytes(),(self.root/'p1.c').read_bytes())
    def test_kernel_expression_same_c_and_ir(self):
        short='kernel total(a:u64[]) -> u64 => sum(a*a)\nkernel mapit(a:u64[]) -> u64[] => a*2'
        long='kernel total(a:u64[]) -> u64 { return sum(a*a); }\nkernel mapit(a:u64[]) -> u64[] { return a*2; }'
        for idx,text in enumerate((short,long)):
            source=self.source(text)
            for cmd,ext in [('emit','c'),('emit-ir','ll')]:
                p=self.cmd(cmd,source,'-o',self.root/f'k{idx}.{ext}')
                self.assertEqual(p.returncode,0,p.stderr)
        self.assertEqual((self.root/'k0.c').read_bytes(),(self.root/'k1.c').read_bytes())
        self.assertEqual((self.root/'k0.ll').read_bytes(),(self.root/'k1.ll').read_bytes())
    def test_kernel_import_expression_body(self):
        self.source('kernel first(a:u64[]) -> u64 => sum(a)','lib/first.aev')
        p=self.cmd('check',self.source('import "lib/first.aev"\nkernel second(a:u64[]) -> u64 => sum(a*a)'))
        self.assertEqual(p.returncode,0,p.stderr)
