import os,sys,subprocess,tempfile,io,unittest,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command
from web.wsgi import create_app,parse_cgi
class WSGITests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory();cls.d=Path(cls.tmp.name)
        cls.exe=cls.d/('web.exe' if sys.platform=='win32' else 'web')
        subprocess.run([*compiler_command(),'build',str(ROOT/'examples/web.aev'),'-o',str(cls.exe)],check=True,capture_output=True,timeout=60)
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def request(self,app,path='/health',method='GET',body=b'',length=None):
        output={}
        def start(status,headers):output.update(status=status,headers=dict(headers))
        chunks=app({'CONTENT_LENGTH':str(len(body) if length is None else length),'REQUEST_METHOD':method,'PATH_INFO':path,'wsgi.input':io.BytesIO(body)},start)
        return output,b''.join(chunks)
    def test_health(self):
        meta,body=self.request(create_app(self.exe))
        self.assertEqual(meta['status'],'200 OK');self.assertEqual(body,b'{"status":"ok"}\n')
    def test_head(self):
        meta,body=self.request(create_app(self.exe),method='HEAD')
        self.assertEqual(body,b'');self.assertGreater(int(meta['headers']['Content-Length']),0)
    def test_body_limit(self):
        meta,_=self.request(create_app(self.exe),length=1048577)
        self.assertTrue(meta['status'].startswith('400'))
    def test_invalid_headers(self):
        for raw in [b'hello',b'Content-Type: text/plain\nContent-Type: x\n\nbody',b'Status: 100 Continue\nContent-Type: text/plain\n\nbody']:
            with self.subTest(raw=raw),self.assertRaises(ValueError):parse_cgi(raw)
    def test_timeout(self):
        source=self.d/'loop.aev';source.write_text('fn main()->void{while(true){}}')
        exe=self.d/('loop.exe' if sys.platform=='win32' else 'loop')
        subprocess.run([*compiler_command(),'build',str(source),'-o',str(exe)],check=True,capture_output=True,timeout=60)
        meta,_=self.request(create_app(exe,timeout=.15));self.assertTrue(meta['status'].startswith('502'))
    def test_output_limit(self):
        source=self.d/'noisy.aev';source.write_text('fn main()->void{while(true){print("0123456789012345678901234567890123456789012345678901234567890123456789");}}')
        exe=self.d/('noisy.exe' if sys.platform=='win32' else 'noisy')
        subprocess.run([*compiler_command(),'build',str(source),'-o',str(exe)],check=True,capture_output=True,timeout=60)
        meta,_=self.request(create_app(exe,timeout=5));self.assertTrue(meta['status'].startswith('502'))
if __name__=='__main__':unittest.main(verbosity=2)
