"""Native-compiler, portable library and AI integration regressions."""
import ctypes.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import unittest
import urllib.request
import urllib.error
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command
class Mock(BaseHTTPRequestHandler):
    def log_message(self,*a): pass
    def do_GET(self):
        self.respond({'status':'ok'})
    def respond(self,v,status=200):
        b=json.dumps(v).encode();self.send_response(status);self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(b)));self.end_headers();self.wfile.write(b)
    def do_POST(self):
        b=json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        if self.path=='/api/chat':
            if b['model']=='invalid':content='fn main() -> void { print(made_up()); }'
            elif b['model']=='draft':content='fn main() -> void { print("Generated!"); }'
            else:content='Ollama response: '+b['messages'][0]['content']
            self.respond({'message':{'content':content}})
        elif self.path=='/v1/chat/completions':
            self.respond({'choices':[{'message':{'content':'Compatible response: '+b['messages'][0]['content']}}]})
        elif self.path=='/api/embed':self.respond({'embeddings':[[0.25,-0.5,1.0]]})
        elif self.path=='/v1/embeddings':self.respond({'data':[{'embedding':[0.25,-0.5,1.0]}]})
        else:self.respond({'error':'missing'},404)
class RC3(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory();cls.d=Path(cls.tmp.name)
        cls.compiler=compiler_command();cls.n=0
        cls.http=ThreadingHTTPServer(('127.0.0.1',0),Mock)
        cls.thread=threading.Thread(target=cls.http.serve_forever,daemon=True);cls.thread.start()
        cls.base=f'http://127.0.0.1:{cls.http.server_port}'
    @classmethod
    def tearDownClass(cls):
        cls.http.shutdown();cls.http.server_close();cls.thread.join();cls.tmp.cleanup()
    def compile(self,code,extra=()):
        RC3.n+=1;src=self.d/f'p{RC3.n}.aev';src.write_text(code,encoding='utf-8')
        dest=src.with_suffix('.exe' if sys.platform=='win32' else '')
        p=subprocess.run([*self.compiler,'build',str(src),'-o',str(dest),*extra],capture_output=True,text=True,timeout=60)
        self.assertEqual(p.returncode,0,p.stderr);return dest
    def run_src(self,src,args=(),extra=()):
        exe=self.compile(src,extra);return subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=15)
    def output(self,src,out,args=(),extra=()):
        p=self.run_src(src,args,extra);self.assertEqual(p.returncode,0,p.stderr);self.assertEqual(p.stdout,out)
    def network_available(self):
        if not (os.environ.get('AEVRIX_CURL_LIBRARY') or ctypes.util.find_library('curl') or sys.platform=='darwin'):
            self.skipTest("native libcurl not configured")
    def test_native_version_and_no_python(self):
        p=subprocess.run([*self.compiler,'--version'],capture_output=True,text=True,check=True)
        self.assertIn('native C++ frontend',p.stdout)
        # Type checker must not launch Python or another compiler.
        if sys.platform!='win32':
            p=subprocess.run([*self.compiler,'check',str(ROOT/'examples/project/main.aev')],env={**os.environ,'PATH':''},capture_output=True,text=True)
            self.assertEqual(p.returncode,0,p.stderr)
    def test_host_identity(self):
        import platform
        m=platform.machine().lower();m={'amd64':'x86_64','aarch64':'arm64'}.get(m,m)
        host={'darwin':'macos','win32':'windows'}.get(sys.platform,sys.platform)+'-'+m
        p=subprocess.run([*self.compiler,'--host'],capture_output=True,text=True,check=True)
        self.assertEqual(p.stdout.strip(),host)
    def test_backend_paths_with_spaces(self):
        folder=self.d/'folder with spaces';folder.mkdir()
        src=folder/'my program.aev';src.write_text('fn main()->void{print("portable");}',encoding='utf-8')
        dest=folder/('my output.exe' if sys.platform=='win32' else 'my output')
        p=subprocess.run([*self.compiler,'build',str(src),'-o',str(dest),'--release'],capture_output=True,text=True,timeout=60)
        self.assertEqual(p.returncode,0,p.stderr)
        self.assertEqual(subprocess.check_output([str(dest)],text=True),'portable\n')
    def test_native_multipage_docs_server(self):
        root=self.d/'site';root.mkdir();(root/'index.html').write_text('home');(root/'ai').mkdir();(root/'ai/index.html').write_text('AI');(root/'downloads').mkdir();(root/'downloads/Aevrix-1.0.0-GA-Candidate.zip').write_bytes(b'PK\x03\x04')
        (root/'private.txt').write_text('private')
        p=subprocess.Popen([*self.compiler,'docs','--port','0','--root',str(root)],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        try:
            line=p.stdout.readline();self.assertIn('http://127.0.0.1:',line)
            base='http://'+line.split('http://',1)[1].split()[0]
            for path,data in [('/ai/',b'AI'),('/downloads/Aevrix-1.0.0-GA-Candidate.zip',b'PK\x03\x04')]:
                with urllib.request.urlopen(base+path,timeout=5) as response:self.assertEqual(response.read(),data)
            for path in ['/private.txt','/ai/../private.txt','/downloads/../../private.txt']:
                with self.assertRaises(urllib.error.HTTPError) as err:urllib.request.urlopen(base+path,timeout=5)
                self.assertEqual(err.exception.code,404)
        finally:
            p.terminate();p.communicate(timeout=10)
    def test_native_docs_server(self):
        root=self.d/'docs-fixture';root.mkdir();(root/'index.html').write_bytes(b'<html><body>Fixture</body></html>');(root/'styles.css').write_bytes(b'body{color:black}')
        p=subprocess.Popen([*self.compiler,'docs','--port','0','--root',str(root)],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        try:
            line=p.stdout.readline()
            self.assertIn('http://127.0.0.1:',line)
            url=line.split('http://',1)[1].split()[0]
            base='http://'+url
            with urllib.request.urlopen(base+'/index.html',timeout=5) as r:
                self.assertEqual(r.read(),(root/'index.html').read_bytes())
            with urllib.request.urlopen(urllib.request.Request(base+'/styles.css',method='HEAD'),timeout=5) as r:
                self.assertEqual(r.status,200);self.assertEqual(r.read(),b'')
            with self.assertRaises(urllib.error.HTTPError) as err:
                urllib.request.urlopen(base+'/../runtime/av_runtime.c',timeout=5)
            self.assertEqual(err.exception.code,404)
        finally:
            p.terminate();p.communicate(timeout=10)
    def test_embedded_runtime_sync(self):
        h=(ROOT/'native/embedded_runtime.hpp').read_text()
        for filename in ['av_runtime.h','av_runtime.c','av_db.c','av_std.c','av_json.c','av_http.c','av_dict.c','av_task.c']:
            name=filename.replace('.','_')
            start='const char* '+name+' = R"AEVRIX_SRC('
            self.assertIn(start+(ROOT/'runtime'/filename).read_text()+')AEVRIX_SRC";',h)
    def test_native_bad_source(self):
        for bad in ['fn main()->void{let t=true+false;}','fn main()->u64{}','fn main()->void{print(made_up());}','fn main()->void{print(18446744073709551616);}','kernel x(a:u64[])->u64{return count(a);}','fn main()->void{print("bad\\q");}']:
            path=self.d/'bad.aev';path.write_text(bad)
            p=subprocess.run([*self.compiler,'check',str(path)],capture_output=True,text=True)
            self.assertNotEqual(p.returncode,0,bad)
    def test_std_strings(self):
        self.output('''fn main()->void{if(true){
          print(str_trim("  abc \\t"));print(str_upper("Abc"));print(str_lower("XYZ"));
          print(str_slice("abcdef",1,3));print(str_replace("aba","a","xx"));
          print(str_repeat("ab",3));print(str_contains("abc","bc"));print(str_starts("abc","ab"));print(str_ends("abc","bc"));print(str_find("abc","z"));
        }print(memory_live());}''','abc\nABC\nxyz\nbcd\nxxbxx\nababab\ntrue\ntrue\ntrue\n18446744073709551615\n0\n')
    def test_std_math(self):
        self.output('''fn main()->void{print(parse_i64("-9223372036854775808"));print(i64_str(-to_i64(15)));print(parse_f64("-1.25e2"));print(f64_str(1.25));print(f64_u64(4.9));print(f64_i64(-4.9));print(u64_f64(9));print(math_sqrt(81.0));print(math_pow(2.0,4.0));print(math_floor(3.9));print(math_ceil(3.1));print(bit_count(255));print(bit_clz(0));print(bit_ctz(8));}''','-9223372036854775808\n-15\n-125\n1.25\n4\n-4\n9\n9\n16\n3\n4\n8\n64\n3\n')
    def test_std_vectors(self):
        self.output('''fn main()->void{if(true){let a=array_u64(4);a[0]=4;a[1]=1;a[2]=2;a[3]=3;let b=clone_u64(a);sort_u64(b);print(b[0]);print(a[0]);print(search_u64(b,3));print(sum_u64(b));let c=slice_u64(b,1,2);print(c[1]);let d=array_f64(3);fill_f64(d,2.0);print(dot_f64(d,d));}print(memory_live());}''','1\n4\n2\n10\n3\n12\n0\n')
    def test_fs_and_system(self):
        d=self.d/'fs'
        self.output('''fn main()->void{print(dir_create(arg(1)));let p=path_join(arg(1),"test.txt");write_file(p,"abc");file_append(p,"def");print(file_exists(p));print(file_size(p));print(read_file(p));print(file_remove(p));print(file_exists(p));let t=monotonic_ns();sleep_ms(2);print(monotonic_ns()>=t);print(unix_ms()>0);print(cpu_count()>0);print(length(os_name())>0);print(length(arch_name())>0);}''','true\ntrue\n6\nabcdef\ntrue\nfalse\ntrue\ntrue\ntrue\ntrue\ntrue\n',(d,))
    def test_json_round_trip(self):
        self.output(r'''fn main()->void{if(true){let j="{\"a\":[1,2.5,-3],\"s\":\"hi\\u0020there\",\"b\":true}";print(json_valid(j));print(json_valid("[1,]"));print(json_kind(j));print(json_has(j,"a"));print(json_string(json_get(j,"s")));print(json_length(json_get(j,"a")));let a=json_f64_array(json_get(j,"a"));print(a[1]);print(json_string(json_quote("line\nquote\"")));}print(memory_live());}''','true\nfalse\nobject\ntrue\nhi there\n3\n2.5\nline\nquote"\n0\n')
    def test_std_fail_closed(self):
        for src,err in [('print(str_slice("abc",1,9));','bounds'),('print(f64_i64(1.0e30));','overflow'),('print(json_get("{}","x"));','not found'),('print(json_string("1"));','not a string'),('print(f64_u64(-1.0));','overflow')]:
            p=self.run_src('fn main()->void{'+src+'}')
            self.assertNotEqual(p.returncode,0);self.assertIn(err,p.stderr)
    def test_http_and_ai_runtime(self):
        self.network_available()
        src='''fn main()->void{if(true){let base=arg(1);print(json_string(json_get(http_get(base,"",5000),"status")));print(ollama_chat(concat(base,"/api/chat"),"test","hello",5000));print(llm_chat(concat(base,"/v1/chat/completions"),"","test","hello",5000));let a=ollama_embed(concat(base,"/api/embed"),"test","hello",5000);let b=llm_embed(concat(base,"/v1/embeddings"),"","test","hello",5000);print(a[1]);print(dot_f64(a,b));}print(memory_live());}'''
        self.output(src,'ok\nOllama response: hello\nCompatible response: hello\n-0.5\n1.3125\n0\n',(self.base,))
    def test_http_no_plaintext_token(self):
        p=self.run_src('fn main()->void{print(http_get(arg(1),"secret",5000));}',(self.base,))
        self.assertNotEqual(p.returncode,0);self.assertIn('require HTTPS',p.stderr);self.assertNotIn('secret',p.stderr)
    def test_native_ai_draft(self):
        self.network_available();out=self.d/'draft.aev';cmd=[*self.compiler,'ai','generate','Create a hello program','--provider','ollama','--endpoint',self.base+'/api/chat','--model','draft','-o',str(out)]
        p=subprocess.run(cmd,capture_output=True,text=True,timeout=15);self.assertEqual(p.returncode,0,p.stderr)
        self.assertEqual(out.read_text(),'fn main() -> void { print("Generated!"); }\n')
        p=subprocess.run(cmd,capture_output=True,text=True,timeout=15);self.assertNotEqual(p.returncode,0);self.assertIn('overwrite',p.stderr)
        new=self.d/'invalid.aev';cmd[cmd.index('draft')]='invalid';cmd[-1]=str(new)
        p=subprocess.run(cmd,capture_output=True,text=True,timeout=15);self.assertNotEqual(p.returncode,0);self.assertFalse(new.exists())
