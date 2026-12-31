"""Native revision 5: monomorphization, owned records, dictionaries, tasks, packages."""
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command

class Revision5(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.compiler=compiler_command()
    def setUp(self):
        temp=tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.d=Path(temp.name)
    def source(self,src,name='main.aev'):
        f=self.d/name;f.parent.mkdir(parents=True,exist_ok=True);f.write_text(src,encoding='utf-8');return f
    def call(self,*args,**kw):
        return subprocess.run([*self.compiler,*map(str,args)],cwd=self.d,capture_output=True,timeout=90,**kw)
    def run_code(self,src,want,flags=(),status=0):
        p=self.call('run',self.source(src),*flags)
        self.assertEqual(p.returncode,status,p.stderr.decode(errors='replace'));self.assertEqual(p.stdout,want.encode());return p
    def reject(self,src,msg):
        p=self.call('check',self.source(src));self.assertNotEqual(p.returncode,0,src);self.assertIn(msg.encode(),p.stderr)
    def test_record_value_copy_owned_fields(self):
        self.run_code('''struct Person { name: str, age: u64 }
fn make(name: str) -> Person { return Person(name + "!", 5) }
fn work() {
    var p = make("A")
    let b = p
    p.name += "?"
    p.age += 1
    print(p.name, b.name, p.age, b.age, make("B").name)
}
work()
print(memory_live())
''','A!? A! 6 5 B!\n0\n')
    def test_nested_record_fields_and_handles(self):
        self.run_code('''struct Item { value: str }
struct Box { item: Item, data: u64s }
fn f() -> Box { return Box(Item("abc" + "!"), [2,3]) }
fn work() {
    let box = f()
    let alias = box.item
    print(alias.value, box.data[1], f().item.value)
}
work()
print(memory_live())
''','abc! 3 abc!\n0\n')
    def test_record_assignment_and_early_return(self):
        self.run_code('''struct Container { text: str }
fn f(n: u64) -> Container {
    var item = Container("x" + "y")
    for i in range(n) {
        item = Container(item.text + "z")
        if i == 1 { return item }
    }
    return item
}
fn work() { print(f(5).text) }
work()
print(memory_live())
''','xyzz\n0\n')
    def test_struct_diagnostics(self):
        for s,m in [('struct X { a: u64, a: str }\nprint(0)','duplicate field'),('struct X { a: X }\nprint(0)','invalid type'),
                    ('struct X { a:u64 }\nlet x=X(1)\nx.a=2','mutable struct'),('struct X { a:u64 }\nprint(X("wrong").a)','expects u64'),
                    ('struct X { a:u64 }\nprint(X(1).missing)','unknown field'),('struct X { a:u64 }\nprint(X(1)==X(1))','cannot be compared')]:
            with self.subTest(s=s):self.reject(s,m)
    def test_generic_specializations(self):
        self.run_code('''struct Item { value: str }
fn identity[T](x:T)->T { return x }
fn twice[T](x:T)->T { return x+x }
fn pair[A,B](a:A,b:B)->B { return b }
fn f(){
    print(twice[u64](7), twice[i64](-4i64), twice[f64](1.25), twice[str]("hi"))
    print(identity[Item](Item("a"+"b")).value, pair[u64,str](1,"ok"))
}
f()
print(memory_live())
''','14 -8 2.5 hihi\nab ok\n0\n')
    def test_recursive_generic_and_import(self):
        self.source('fn count[T](n:u64,x:T)->T { if n==0 { return x } return count[T](n-1,x) }','lib/math.aev')
        self.run_code('import "lib/math.aev"\nprint(count[str](4,"ok"))','ok\n')
    def test_generic_rejects_bad_specializations(self):
        for s,m in [('fn f[T](x:T)->T {return x+x}\nprint(f[bool](true))','numeric operands'),
                    ('fn f[T](x:T)->T{return x}\nprint(f[u64,str](2))','wrong number'),
                    ('fn f[T](x:T)->T{return x}\nprint(f[Missing](2))','unknown generic type'),
                    ('fn f[T](x:T)->T{return x}\nprint(f(2))','unknown expression')]:
            with self.subTest(s=s):self.reject(s,m)
    def test_dictionary_hash_growth_remove_reinsert(self):
        self.run_code('''fn work(){
    let d=dict_u64()
    for i in range(5000) { d[to_str(i)] = i*3 }
    for i in range(0,5000,2) { assert(remove(d,to_str(i))) }
    for i in range(0,5000,2) { put(d,to_str(i),i+1) }
    var total=0
    for i in range(5000) { total += d[to_str(i)] }
    print(len(d),total,get(d,"missing",99),has(d,"1"),remove(d,"missing"))
}
work()
print(memory_live())
''','5000 25000000 99 true false\n0\n')
    def test_string_dictionary_lifetimes(self):
        self.run_code('''struct Holder { words: dict_str }
fn work(){
    let d=dict_str()
    let h=Holder(d)
    d[""] = "a"+"b"
    let before=d[""]
    d[""] += "c"
    print(before, h.words[""], get(d,"missing","fallback"))
    assert(remove(d,""))
    print(before,len(h.words))
}
work()
print(memory_live())
''','ab abc fallback\nab 0\n0\n')
    def test_dictionary_other_types(self):
        self.run_code('''fn work(){
    let i=dict_i64()
    i["x"]=-5i64
    i["x"]+=2i64
    let f=dict_f64()
    f["x"]=2.5
    f["x"]*=2.0
    let b=dict_bool()
    b["x"]=true
    print(get(i,"x"),get(f,"x"),b["x"])
}
work()
print(memory_live())
''','-3 5 true\n0\n')
    def test_dictionary_errors(self):
        self.reject('let d=dict_u64()\nd["key"]=1i64','value type mismatch')
        self.reject('let d=dict_str()\nprint(d[1])','key must be str')
        p=self.call('run',self.source('let d=dict_u64()\nprint(d["unknown"])'));self.assertNotEqual(p.returncode,0);self.assertIn(b'key not found',p.stderr)
    def test_nonfatal_parse(self):
        self.run_code('''for i in range(3) {
    let x=try_parse_u64("18446744073709551615")
    assert(x.ok && x.value==18446744073709551615)
}
print(try_parse_u64("18446744073709551616").ok, try_parse_u64("").ok, try_parse_u64("-1").ok)
print(try_parse_i64("-9223372036854775808").value,try_parse_i64("9223372036854775808").ok)
print(try_parse_i64("+42").value)
''','false false false\n-9223372036854775808 false\n42\n')
    def test_tasks_parallel_join_and_alias(self):
        self.run_code('''task aggregate(n:u64)->u64 {
    var sum=0
    for i in range(n) {sum+=i}
    return sum
}
task square(n:u64)->u64{return n*n}
task twice(n:u64)->u64 {return square(n)+square(n)}
fn work(){
    let a=spawn(aggregate,100000)
    let b=spawn(twice,7)
    let alias=a
    print(await(a),await(b),await(alias))
}
work()
print(memory_live())
''','4999950000 98 4999950000\n0\n')
    def test_tasks_failure_recovery(self):
        self.run_code('''task fail(n:u64)->u64 {return 1/n}
task negate(n:i64)->i64 {return -n}
task invert(b:bool)->bool{return !b}
task halve(x:f64)->f64{return x/2.0}
fn work(){
    let bad=spawn(fail,0)
    let r=try_await(bad)
    print(r.ok,r.value,try_await(bad).ok)
    let bad2=spawn(negate,-9223372036854775808i64)
    print(try_await(bad2).ok)
    let b=spawn(invert,true)
    let x=spawn(halve,5.0)
    print(await(b),await(x))
}
work()
print(memory_live())
''','false 0 false\nfalse\nfalse 2.5\n0\n')
    def test_task_scope_joins_and_bound(self):
        self.run_code('''task square(n:u64)->u64 {return n*n}
fn work(){
    for i in range(100) {
        let abandoned=spawn(square,i)
        if i==3 {continue}
    }
}
work()
print(memory_live())
''','0\n')
        s='task square(n:u64)->u64{return n*n}\n'+'\n'.join('let t%d=spawn(square,1)'%i for i in range(33))
        p=self.call('run',self.source(s));self.assertNotEqual(p.returncode,0);self.assertIn(b'32 unjoined',p.stderr)
    def test_task_restrictions(self):
        for s,m in [('task f(n:u64)->u64{print(n);return n}\nprint(f(1))','only call other task'),
                    ('fn g()->u64{return 1}\ntask f()->u64{return g()}\nprint(f())','only call other task'),
                    ('task f(s:str)->u64{return 1}\nprint(1)','parameters must be scalar'),
                    ('task f()->u64{let a=[1,2];return a[0]}\nprint(f())','cannot allocate arrays'),
                    ('fn g()->u64{return 1}\nlet t=spawn(g)','task function name')]:
            with self.subTest(s=s):self.reject(s,m)
    def test_native_package_lifecycle(self):
        source=self.source('import "lib/value.aev"\nfn answer()->u64{return value()}','dependency/main.aev')
        self.source('fn value()->u64{return 42}','dependency/lib/value.aev')
        for args in [('pkg','init','project'),('pkg','add','math',source),('pkg','list')]:
            p=self.call(*args);self.assertEqual(p.returncode,0,p.stderr)
        self.assertEqual(p.stdout.replace(b"\r\n",b"\n"),b'import "packages/math/main.aev"\n')
        self.source('import "packages/math/main.aev"\nprint(answer())')
        p=self.call('pkg','run','--release');self.assertEqual(p.returncode,0,p.stderr);self.assertEqual(p.stdout,b'42\n')
        self.assertNotEqual(self.call('pkg','add','math',source).returncode,0)
        self.assertEqual(self.call('pkg','remove','math').returncode,0);self.assertFalse((self.d/'packages/math').exists())
    def test_package_rejects_executables_and_invalid_names(self):
        self.assertEqual(self.call('pkg','init','safe').returncode,0)
        p=self.source('print("not a library")','bad/file.aev')
        self.assertNotEqual(self.call('pkg','add','bad',p).returncode,0)
        self.assertNotEqual(self.call('pkg','add','../bad',p).returncode,0)
        self.assertFalse((self.d/'packages/bad').exists())
        self.assertNotEqual(self.call('pkg','init','safe').returncode,0)
