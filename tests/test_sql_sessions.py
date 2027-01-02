"""Persistent native SQL sessions; mock ABI tests, not live service qualification."""
import os, shutil, subprocess, sys, tempfile, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command

class SQLSessions(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.compiler=compiler_command()
        tmp=tempfile.TemporaryDirectory();cls.addClassCleanup(tmp.cleanup);cls.d=Path(tmp.name)
        cls.lib=cls.d/('fixture.dll' if sys.platform=='win32' else 'fixture.dylib' if sys.platform=='darwin' else 'fixture.so')
        cc=os.environ.get('AEVRIX_CC') or os.environ.get('CC') or shutil.which('cc') or shutil.which('gcc') or shutil.which('clang')
        flags=['-shared'] if sys.platform=='win32' else ['-dynamiclib'] if sys.platform=='darwin' else ['-fPIC','-shared']
        subprocess.run([cc,*flags,str(ROOT/'tests/sql_client_fixture.c'),'-o',str(cls.lib)],check=True,capture_output=True,timeout=60)
    def run_program(self,driver,body,expected,status=0,error=''):
        p=self.d/'main.aev';p.write_text('fn work() {\nlet s=sql_open("'+driver+'","fixture")\n'+body+'\n}\nwork()\nprint(memory_live())\n',encoding='utf-8')
        env={**os.environ,'AEVRIX_POSTGRES_LIBRARY':str(self.lib),'AEVRIX_MYSQL_LIBRARY':str(self.lib),'AEVRIX_MYSQL_USER':'fixture'}
        r=subprocess.run([*self.compiler,'run',str(p),'--release'],cwd=self.d,env=env,capture_output=True,text=True,timeout=90)
        self.assertEqual(r.returncode,status,r.stderr);self.assertEqual(r.stdout,expected);self.assertIn(error,r.stderr)
    def exercise(self,driver):
        self.run_program(driver,'''print(sql_exec2(s,"WRITE","x'","b\\\\c"))
if true {
 let rows=sql_query2(s,"READ","a","b")
 while sql_step(rows) {
    print(sql_columns(rows),sql_text(rows,0),sql_is_null(rows,1))
 }
}
print(sql_scalar2(s,"READ","a","b"))
print(sql_scalar2(s,"READ","a","b"))
''','1\n2 one false\n2 two true\none\none\n0\n')
    def test_postgres_reuse_and_stream(self):self.exercise('postgres')
    def test_mysql_reuse_and_stream(self):self.exercise('mysql')
    def test_mariadb_reuse_and_stream(self):self.exercise('mariadb')
    def test_active_cursor_rejects_reuse(self):
        self.run_program('postgres','''print(sql_exec2(s,"WRITE","x'","b\\\\c"))
let rows=sql_query2(s,"READ","a","b")
print(sql_scalar2(s,"READ","a","b"))''','1\n',1,'open cursor')
    def test_row_bounds(self):
        self.run_program('mysql','''print(sql_exec2(s,"WRITE","x'","b\\\\c"))
let rows=sql_query2(s,"READ","a","b")
print(sql_text(rows,0))''','1\n',1,'row or column unavailable')

    def test_transactions_and_extended_parameters(self):
        for driver in ('postgres','mysql','mariadb'):
            with self.subTest(driver=driver):
                self.run_program(driver,'''sql_begin(s)
print(sql_exec3(s,"WRITE3","a","b","c"))
sql_rollback(s)
sql_begin(s)
print(sql_exec4(s,"WRITE4","a","b","c","d"))
sql_commit(s)
if true {
 let rows=sql_query3(s,"READ3","a","b","c")
 while sql_step(rows) { print(sql_text(rows,0)) }
}
if true {
 let rows=sql_query4(s,"READ4","a","b","c","d")
 assert(sql_step(rows))
 print(sql_text(rows,0))
}
print(sql_scalar3(s,"READ3","a","b","c"))
print(sql_scalar4(s,"READ4","a","b","c","d"))
''','1\n1\none\ntwo\none\none\none\n0\n')
    def test_transaction_state_and_busy_cursor(self):
        for driver in ('postgres','mysql'):
            with self.subTest(driver=driver):
                self.run_program(driver,'sql_commit(s)','',1,'no active SQL transaction')
                self.run_program(driver,'sql_begin(s)\nsql_begin(s)','',1,'already active')
                self.run_program(driver,'''sql_begin(s)
let count=sql_exec3(s,"WRITE3","a","b","c")
let rows=sql_query3(s,"READ3","a","b","c")
sql_rollback(s)''','',1,'open cursor')
