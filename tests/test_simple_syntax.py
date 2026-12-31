"""Common syntax stays statically typed, native, and backward compatible."""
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

class SimpleSyntax(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.compiler=compiler_command()
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.d=Path(self.temp.name)
    def source(self,text,name='main.aev'):
        p=self.d/name;p.parent.mkdir(parents=True,exist_ok=True)
        p.write_bytes(text.encode());return p
    def cmd(self,*args):
        return subprocess.run([*self.compiler,*map(str,args)],capture_output=True,text=True,timeout=60)
    def run_code(self,text,expected):
        file=self.source(text)
        exe=self.d/('program.exe' if os.name=='nt' else 'program')
        self.assertEqual(self.cmd('check',file).returncode,0)
        built=self.cmd('build',file,'-o',exe)
        self.assertEqual(built.returncode,0,built.stderr)
        run=subprocess.run([str(exe)],capture_output=True,text=True,timeout=30)
        self.assertEqual((run.returncode,run.stdout),(0,expected),run.stderr)
    def test_one_line_and_crlf(self):
        self.run_code('print("Hello, Aevrix!")','Hello, Aevrix!\n')
        self.run_code('let x = 4\r\nprint(x)\r\n','4\n')
    def test_simple_control_flow(self):
        self.run_code('''var total = 0
for i in range(5) {
    if i == 2 { continue }
    total = total + i
}
while total < 10 {
    total = total + 1
}
if total < 10 { print("low") }
else if total == 10 { print("exact") }
else { print("high") }
print(total)
for (i in range(2, 4)) { print(i); }
''','exact\n10\n2\n3\n')
    def test_void_functions_and_forward_calls(self):
        self.run_code('''fn greet(name: str) { print(prefix() + name) }
fn prefix() -> str { return "Hello, " }
greet("Nick")
''','Hello, Nick\n')
    def test_array_literals_and_iteration(self):
        self.run_code('''fn arrays() {
    let a = [1, 2, 3,]
    var total = 0
    for value in a { total = total + value }
    print(total)
    for value in [1.5, 2.5] {
        print(value)
    }
}
arrays()
print(memory_live())
''','6\n1.5\n2.5\n0\n')
    def test_iteration_break_continue_return_cleanup(self):
        self.run_code('''fn first() -> u64 {
    for value in [1, 2, 3] {
        if value == 1 { continue }
        return value
    }
    return 0
}
print(first())
for value in [7, 8] { print(value); break }
print(memory_live())
''','2\n7\n0\n')
    def test_string_ownership(self):
        self.run_code('''fn concat_demo() {
    let prefix = "A" + "B"
    let combined = prefix + "C" + "D"
    print(combined)
}
concat_demo()
print(memory_live())
''','ABCD\n0\n')
    def test_imports_newline_and_no_side_effects(self):
        self.source('fn twice(x: u64) -> u64 { return x * 2 }','lib/math.aev')
        self.run_code('import "lib/math.aev"\nprint(twice(8))','16\n')
        self.source('print("must not run")','lib/math.aev')
        p=self.cmd('check',self.d/'main.aev')
        self.assertNotEqual(p.returncode,0)
        self.assertIn('imported modules must contain only function, task or struct declarations',p.stderr)
    def test_invalid_simple_syntax(self):
        for text in ['print(1) print(2)','fn main() {}\nprint(1)','let a = [1, 2.0]','let a = []','x = 2',
                     'let a = 1\na = 2','fn bad() -> u64 { return }\nprint(1)','for x in 3 { print(x) }',
                     'fn main() {}\nfn main() {}','let a = "a" - "b"']:
            with self.subTest(text=text):
                self.assertNotEqual(self.cmd('check',self.source(text)).returncode,0)
                with self.assertRaises(CompileError):GeneralParser(text).parse()
    def test_same_generated_c(self):
        for idx,text in enumerate(['fn main() -> void { print("Hello"); }','print("Hello")']):
            p=self.cmd('emit',self.source(text),'-o',self.d/f'out{idx}.c')
            self.assertEqual(p.returncode,0,p.stderr)
        self.assertEqual((self.d/'out0.c').read_bytes(),(self.d/'out1.c').read_bytes())
    def test_python_reference_parity(self):
        source=self.source('''fn label(x: str) { print("value: " + x) }
label("ok")
for i in [3, 5] { print(i) }
''')
        functions=GeneralParser(source.read_text()).parse()
        self.assertEqual([f.name for f in functions],['label','main'])
        generated=generate_general(functions,True)
        self.assertIn("av_retain_u64s",generated)
        self.assertIn("av_concat",generated)
        self.assertIn("avg_main();",generated)

if __name__=='__main__':unittest.main()
