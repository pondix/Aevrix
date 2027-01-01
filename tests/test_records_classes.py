"""Checked monomorphized value records and statically dispatched class methods."""
import subprocess, sys, tempfile, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command

class RecordsClasses(unittest.TestCase):
    @classmethod
    def setUpClass(cls): cls.compiler=compiler_command()
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.d=Path(tmp.name)
    def call(self,src,mode='run'):
        p=self.d/'main.aev';p.write_text(src,encoding='utf-8')
        return subprocess.run([*self.compiler,mode,str(p)],cwd=self.d,capture_output=True,text=True,timeout=90)
    def works(self,src,expected):
        p=self.call(src);self.assertEqual(p.returncode,0,p.stderr);self.assertEqual(p.stdout,expected)
    def rejects(self,src,msg):
        p=self.call(src,'check');self.assertNotEqual(p.returncode,0);self.assertIn(msg,p.stderr)
    def test_generic_construction_and_typed_binding(self):
        self.works('''struct Box[T] { value: T }
let a: Box[u64] = Box[u64](42)
let b = Box[str]("hello")
print(a.value, b.value)
''','42 hello\n')
    def test_multiple_parameters_nested_records(self):
        self.works('''struct Pair[A,B] { first:A, second:B }
struct Holder { data:Pair[u64,Pair[str,u64]] }
let h=Holder(Pair[u64,Pair[str,u64]](7,Pair[str,u64]("hi",8)))
print(h.data.first,h.data.second.first,h.data.second.second)
''','7 hi 8\n')
    def test_generic_return_function_and_ownership(self):
        self.works('''struct Box[T] { item:T }
fn box[T](x:T) -> Box[T] => Box[T](x)
fn identity[T](x:T)->T => x
fn work() {
    var a=box[str]("a"+"b")
    let b=identity[Box[str]](a)
    a.item += "c"
    print(a.item,b.item)
}
work()
print(memory_live())
''','abc ab\n0\n')
    def test_record_errors(self):
        for src,msg in [('struct Box[T]{value:T}\nprint(Box[str](1).value)','expects str'),
                        ('struct Box[T]{value:T}\nprint(Box[u64,str](1).value)','wrong number'),
                        ('struct Box[T]{next:Box[T]}\nlet b=Box[u64](1)','recursive generic record'),
                        ('struct Box[T]{value:T}\nlet b:Box[str]=Box[u64](1)','invalid initializer type')]:
            with self.subTest(src=src):self.rejects(src,msg)
    def test_class_value_methods(self):
        self.works('''class Counter {
    value: u64
    fn plus(self, n) -> Counter => Counter(self.value+n)
    fn show(self) -> void { print(self.value) }
}
count := Counter(1)
let old=count
count=count.plus(2).plus(3)
count.show()
old.show()
''','6\n1\n')
    def test_class_owned_method_and_chaining(self):
        self.works('''class Label {
    text: str
    fn decorate(self, suffix:str) -> Label => Label(self.text + suffix)
    fn text_len(self) => len(self.text)
}
fn work() {
    let a=Label("a"+"b")
    let b=a.decorate("!").decorate("?")
    print(a.text,b.text,b.text_len())
}
work()
print(memory_live())
''','ab ab!? 4\n0\n')
    def test_class_import_and_method_errors(self):
        (self.d/'model.aev').write_text('''class Thing {
value:u64
fn add(self,n) => self.value+n
}''')
        self.works('import "model.aev"\nprint(Thing(4).add(3))','7\n')
        self.rejects('import "model.aev"\nprint(Thing(4).add("x"))','method argument type mismatch')
        self.rejects('import "model.aev"\nprint(Thing(4).wow())','unknown method')
        self.rejects('class Thing { x:u64\nfn bad(self) -> void { self.x=1 } }\nThing(1).bad()','mutable struct')
    def test_class_reserved_generated_name(self):
        self.rejects('fn _aev_method_1_X_f(x) => x\nprint(1)','reserved compiler identifier')
    def test_try_checked_propagation(self):
        self.works('''struct Result[T] { ok:bool, value:T, error:str }
fn parse(text:str) -> Result[str] {
    if text=="bad" { return Result[str](false,"","bad"+" input") }
    return Result[str](true,text+"!","")
}
fn work(text:str) -> Result[str] {
    let owned="x"+"y"
    let value = try parse(text)
    return Result[str](true,owned+value,"")
}
fn show() {
    let a=work("ok")
    let b=work("bad")
    print(a.ok,a.value,b.ok,b.error)
}
show()
print(memory_live())
''','true xyok! false bad input\n0\n')
    def test_try_type_mismatch(self):
        self.rejects('let x=try try_parse_u64("3")\nprint(x)','try requires a result record matching')
    def test_try_builtin_result(self):
        self.works('''fn square(text:str) -> ParseU64 {
    let x = try try_parse_u64(text)
    return try_parse_u64(to_str(x*x))
}
print(square("3").value,square("bad").ok)
''','9 false\n')
