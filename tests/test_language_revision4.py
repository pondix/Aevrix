"""Language revision 4: independent compiler, ownership and execution regressions."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command
from aevrix.general import GeneralParser,generate_general
from aevrix.compiler import CompileError

class LanguageRevision4(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.compiler=compiler_command()
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.d=Path(self.temp.name)
    def source(self,text,name='program.aev'):
        p=self.d/name;p.write_bytes(text.encode());return p
    def cmd(self,*args,**opts):
        return subprocess.run([*self.compiler,*map(str,args)],cwd=self.d,capture_output=True,timeout=60,**opts)
    def run_code(self,src,expected,args=(),input=None,status=0):
        p=self.cmd('run',self.source(src),'--',*args,input=input)
        self.assertEqual(p.returncode,status,p.stderr.decode(errors='replace'))
        self.assertEqual(p.stdout,expected.encode())
        return p
    def test_signed_literals_and_legacy_unsigned(self):
        self.run_code('print(-10i64, 42i64, 9223372036854775807i64)\nprint(-9223372036854775808i64)\nprint(0u64, -1)',
                      '-10 42 9223372036854775807\n-9223372036854775808\n0 18446744073709551615\n')
    def test_literal_diagnostics(self):
        for src in ('print(9223372036854775808i64)','print(18446744073709551616u64)',
                    'print(1.5i64)','print(1e2u64)','print(2i64 + 2)',
                    'kernel f(a: u64[]) -> u64 { return sum(a + 1i64); }'):
            with self.subTest(src=src):
                self.assertNotEqual(self.cmd('check',self.source(src)).returncode,0)
    def test_compound_scalars_and_strings(self):
        self.run_code('''fn strings() {
    var s = "hello"
    s += " world"
    print(s)
}
var n = 20
n += 2
n -= 2
n *= 4
n /= 3
n %= 6
var delta = -4i64
delta *= 2i64
delta += 1i64
var f = 2.5
f *= 2.0
strings()
print(n, delta, f)
print(memory_live())
''','hello world\n2 -7 5\n0\n')
    def test_compound_index_and_rhs_order(self):
        self.run_code('''fn index() -> u64 { print("index"); return 0 }
fn rhs(a: u64s) -> u64 { print("rhs"); a[0] = 100; return 2 }
let values = [1, 2]
values[index()] += rhs(values)
print(values[0])
''','index\nrhs\n3\n')
    def test_checked_compound_failure(self):
        for src,msg in [('var n = 9223372036854775807i64\nn += 1i64','signed addition overflow'),
                        ('var n = 3\nn /= 0','division by zero'),
                        ('let v = [1, 2]\nv[2] += 1','out of bounds')]:
            p=self.cmd('run',self.source(src))
            self.assertNotEqual(p.returncode,0);self.assertIn(msg.encode(),p.stderr)
        for src in ('let n = 2\nn += 1','var n = 2\nn += 1i64','var f = 2.0\nf %= 1.0'):
            self.assertNotEqual(self.cmd('check',self.source(src)).returncode,0)
            with self.assertRaises(CompileError):GeneralParser(src).parse()
    def test_range_step_and_overflow(self):
        self.run_code('''for i in range(0, 10, 3) {
    if i == 3 { continue }
    print(i)
}
for i in range(18446744073709551613, 18446744073709551615, 10) { print(i) }
for i in range(8, 2, 1) { print("bad") }
''','0\n6\n9\n18446744073709551613\n')
    def test_zero_step_fails(self):
        p=self.cmd('run',self.source('for i in range(0, 10, 0) { print(i) }'))
        self.assertNotEqual(p.returncode,0);self.assertIn(b'range step must be positive',p.stderr)
    def test_typed_collection_overloads(self):
        self.run_code('''fn work() {
    let v = [9, 2, 7]
    let copy = clone(v)
    sort(copy)
    let part = slice(copy, 1, 2)
    print(len(v), v[0], copy[0], sum(part), len("aevrix"))
    print(slice("abcde", 1, 3), sum([1.5, 2.5]))
}
work()
print(memory_live())
''','3 9 2 16 6\nbcd 4\n0\n')
    def test_user_defined_names_take_precedence(self):
        self.run_code('''fn len(n: u64) -> u64 { return n * 2 }
fn input() -> u64 { return 7 }
print(len(5), input())
''','10 7\n')
    def test_print_mixed_values_and_evaluation_order(self):
        self.run_code('''fn first() -> u64 { print("first"); return 1 }
fn second() -> str { print("second"); return "ok" }
print(first(), second(), true, -2i64, 1.5)
print()
''','first\nsecond\n1 ok true -2 1.5\n\n')
    def test_line_input(self):
        self.run_code('let name = input("Name? ")\nprint("Hello", name)\nprint(input())',
                      'Name? Hello Nick\nsecond\n',input=b'Nick\r\nsecond\n')
        self.run_code('print(input())','\n',input=b'')
    def test_input_rejects_nul_and_overlong_line(self):
        for data,err in [(b'bad\x00line\n',b'NUL'),(b'x'*65537+b'\n',b'exceeds 65536')]:
            p=self.cmd('run',self.source('print(input())'),input=data)
            self.assertNotEqual(p.returncode,0);self.assertIn(err,p.stderr)
    def test_assertions(self):
        self.run_code('assert(true)\nassert(2 == 2, "wrong")\nprint("ok")','ok\n')
        for src,msg in [('assert(false)','assertion failed'),('assert(false, "custom error")','custom error')]:
            p=self.cmd('run',self.source(src));self.assertNotEqual(p.returncode,0);self.assertIn(msg.encode(),p.stderr)
        self.assertNotEqual(self.cmd('check',self.source('assert(1)')).returncode,0)
    def test_run_arguments_status_and_no_artifacts(self):
        self.run_code('fn main() -> u64 { print(arg(1), arg(2)); return 7 }','hello world --flag\n',args=('hello world','--flag'),status=7)
        self.assertEqual([p.name for p in self.d.iterdir()],['program.aev'])
        self.assertNotEqual(self.cmd('run',self.source('kernel f(a:u64[])->u64{return sum(a); }')).returncode,0)
        self.assertNotEqual(self.cmd('run',self.source('print(1)'),'-o',self.d/'out').returncode,0)
    def test_reference_parser_parity(self):
        src='''var x = -3i64
x += 2i64
let v = [2, 4]
v[0] *= 3
for i in range(0, 3, 2) { print(i, len(v)) }
assert(sum(v) == 10)
print(input())
'''
        functions=GeneralParser(src).parse()
        code=generate_general(functions,True)
        for needle in ('av_iadd','av_set_u64','av_sum_u64','av_assert0','av_input0','av_write_u64','range step must be positive'):
            self.assertIn(needle,code)

if __name__=='__main__':unittest.main()
