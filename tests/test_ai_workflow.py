"""Finite, compiler-driven code repair; no actual LLM or network service required."""
import ctypes.util
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import unittest

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command

class Model(BaseHTTPRequestHandler):
    def log_message(self,*args): pass
    def do_POST(self):
        body=json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        self.server.prompts.append(body['messages'][0]['content'])
        self.server.models.append(body['model'])
        responses=self.server.responses
        content=responses.pop(0) if responses else 'print(nonexistent())'
        payload=({'choices':[{'message':{'content':content}}]} if self.path=='/v1/chat/completions'
                 else {'message':{'content':content}})
        data=json.dumps(payload).encode()
        self.send_response(200);self.send_header('Content-Type','application/json')
        self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)

class AIWorkflow(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not (os.environ.get('AEVRIX_CURL_LIBRARY') or ctypes.util.find_library('curl') or sys.platform=='darwin'):
            raise unittest.SkipTest('native libcurl not configured')
        cls.compiler=compiler_command()
        cls.server=ThreadingHTTPServer(('127.0.0.1',0),Model)
        cls.thread=threading.Thread(target=cls.server.serve_forever,daemon=True);cls.thread.start()
        cls.base=f'http://127.0.0.1:{cls.server.server_port}'
    @classmethod
    def tearDownClass(cls):
        cls.server.shutdown();cls.server.server_close();cls.thread.join()
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name);self.server.prompts=[];self.server.responses=[];self.server.models=[]
        self.env={**os.environ,'AEVRIX_AI_API_KEY':'','AEVRIX_AI_PROVIDER':'ollama',
                  'AEVRIX_AI_ENDPOINT':self.base+'/api/chat','AEVRIX_AI_MODEL':'mock'}
    def call(self,*args,responses=(),provider='ollama'):
        self.server.responses=list(responses)
        env={**self.env,'AEVRIX_AI_PROVIDER':provider,'AEVRIX_AI_ENDPOINT':self.base+('/v1/chat/completions' if provider=='openai' else '/api/chat')}
        return subprocess.run([*self.compiler,'ai',*map(str,args)],cwd=self.root,env=env,capture_output=True,text=True,timeout=30)
    def create(self,name,code):
        p=self.root/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(code,encoding='utf-8');return p
    def test_repairs_lexical_and_type_errors(self):
        p=self.call('code','Print 42','-o','new.aev',responses=['print("bad)','print(nonexistent())','```aevrix\nprint(42)\n```'])
        self.assertEqual(p.returncode,0,p.stderr);self.assertEqual(len(self.server.prompts),3)
        self.assertIn('unterminated string',self.server.prompts[1]);self.assertIn('nonexistent',self.server.prompts[2])
        self.assertEqual((self.root/'new.aev').read_text(),'print(42)\n')
        check=subprocess.run([*self.compiler,'check','new.aev'],cwd=self.root,capture_output=True,text=True)
        self.assertEqual(check.returncode,0,check.stderr)
    def test_bounded_failure_no_file(self):
        p=self.call('code','Create CLI','-o','failed.aev','--attempts','2',responses=['print(nonexistent())','```aevrix'])
        self.assertEqual(p.returncode,2,p.stderr);self.assertEqual(len(self.server.prompts),2)
        self.assertFalse((self.root/'failed.aev').exists())
    def test_never_overwrite_existing(self):
        self.create('existing.aev','print(1)')
        p=self.call('improve','existing.aev','-o','existing.aev',responses=['print(2)'])
        self.assertNotEqual(p.returncode,0);self.assertEqual(len(self.server.prompts),0)
        self.assertEqual((self.root/'existing.aev').read_text(),'print(1)')
    def test_suggest_context_bench_and_focus(self):
        self.create('app.aev','import "lib/math.aev"\nprint(double(5))')
        self.create('lib/math.aev','fn double(n:u64)->u64 { return n*2 }')
        self.create('bench.json','{"median_ms":5.5}')
        self.create('secret.txt','private sentinel not shared')
        p=self.call('suggest','app.aev','--context','lib/math.aev','--benchmark','bench.json','--focus','memory',responses=['1. Measure allocations.'],provider='openai')
        self.assertEqual(p.returncode,0,p.stderr);self.assertIn('Measure allocations',p.stdout)
        prompt=self.server.prompts[-1]
        for item in ('Original compiler check: passed','fn double','5.5','memory','do not invent timings'):self.assertIn(item,prompt)
        self.assertNotIn('private sentinel',prompt);self.assertFalse((self.root/'improved.aev').exists())
    def test_improve_import_snapshot_and_original_unchanged(self):
        old='import "lib/math.aev"\nprint(double(5))'
        self.create('app.aev',old);self.create('lib/math.aev','fn double(n:u64)->u64 {return n*2}')
        draft='import "lib/math.aev"\nlet n=double(5)\nprint(n)'
        p=self.call('improve','app.aev','-o','improved.aev','--context','lib/math.aev',responses=[draft])
        self.assertEqual(p.returncode,0,p.stderr);self.assertEqual((self.root/'app.aev').read_text(),old)
        self.assertEqual((self.root/'improved.aev').read_text(),draft+'\n')
        p=subprocess.run([*self.compiler,'check','improved.aev'],cwd=self.root,capture_output=True,text=True)
        self.assertEqual(p.returncode,0,p.stderr)
    def test_model_cannot_import_unselected_file(self):
        self.create('hidden.aev','fn hidden()->u64 {return 1} // private sentinel')
        p=self.call('code','create','-o','draft.aev','--attempts','2',responses=['import "hidden.aev"\nprint(hidden())','print(1)'])
        self.assertEqual(p.returncode,0,p.stderr);self.assertIn('not in explicit --context',self.server.prompts[1])
        self.assertNotIn('private sentinel',' '.join(self.server.prompts))
    def test_model_cannot_escape_project(self):
        p=self.call('code','create','--attempts','1','-o','draft.aev',responses=['import "../other.aev"\nprint(1)'])
        self.assertEqual(p.returncode,2,p.stderr);self.assertIn('escapes project root',p.stderr)
    def test_no_generated_execution(self):
        # If run, this would terminate (and potentially mutate files). Only type check.
        p=self.call('code','create','-o','draft.aev',responses=['assert(false,"must never run")'])
        self.assertEqual(p.returncode,0,p.stderr);self.assertTrue((self.root/'draft.aev').exists())
    def test_reject_bad_option_and_context_type(self):
        self.create('secret.txt','private')
        for args in [('code','test','--attempts','6'),('code','test','--context','secret.txt'),('suggest','missing.aev','-o','x.aev')]:
            p=self.call(*args);self.assertNotEqual(p.returncode,0,p.stderr)
        self.assertEqual(len(self.server.prompts),0)
    def test_fix_existing_bad_source(self):
        self.create('broken.aev','print(nonexistent())')
        p=self.call('fix','broken.aev','-o','fixed.aev','--attempts','1',responses=['print(3)'])
        self.assertEqual(p.returncode,0,p.stderr);self.assertIn('Original compiler check:',self.server.prompts[0])
        self.assertIn('nonexistent',self.server.prompts[0]);self.assertEqual((self.root/'broken.aev').read_text(),'print(nonexistent())')
    def test_kernel_generation(self):
        p=self.call('code','sum of values','-o','kernel.aev',responses=['kernel total(a:u64[]) -> u64 {return sum(a); }'])
        self.assertEqual(p.returncode,0,p.stderr)
    def test_invalid_fence_retried(self):
        p=self.call('code','print 1','--attempts','2',responses=['```aevrix\nprint(1)\n```\nextra','print(1)'])
        self.assertEqual(p.returncode,0,p.stderr);self.assertIn('extra text',self.server.prompts[1])
        self.assertEqual(p.stdout,'print(1)\n')

    def test_develop_review_revision_and_separate_reviewer(self):
        p=self.call('develop','Print 42','-o','draft.aev','--review-model','critic',
                    responses=['print(41)','REVISE\nCorrect the constant to 42.','print(42)','APPROVE\nThe required constant is present.'])
        self.assertEqual(p.returncode,0,p.stderr)
        self.assertEqual(self.server.models,['mock','critic','mock','critic'])
        self.assertEqual((self.root/'draft.aev').read_text(),'print(42)\n')
        report=(self.root/'draft.review.md').read_text()
        self.assertIn('reviewer reported no requested change',report)
        self.assertIn('Writer requests: 2; reviewer requests: 2',report)
        self.assertIn('No generated program was executed',report)
        self.assertIn('Correct the constant to 42',self.server.prompts[2])
    def test_evolve_failed_revision_preserves_last_checked_draft(self):
        self.create('original.aev','print(3)')
        p=self.call('evolve','original.aev','-o','new.aev','--attempts','2',
                    responses=['print(3)','REVISE\nOptimize the expression.','print(not_a_function())','print(still_bad())'])
        self.assertEqual(p.returncode,0,p.stderr)
        self.assertEqual((self.root/'new.aev').read_text(),'print(3)\n')
        self.assertEqual((self.root/'original.aev').read_text(),'print(3)')
        self.assertIn('revision failed compiler checks',(self.root/'new.review.md').read_text())
        self.assertIn('not_a_function',self.server.prompts[-1])
    def test_develop_unrecognized_review_not_approval(self):
        p=self.call('develop','Print one','-o','draft.aev',responses=['print(1)','Looks great!'])
        self.assertEqual(p.returncode,0,p.stderr)
        self.assertIn('review protocol not satisfied',(self.root/'draft.review.md').read_text())
        self.assertEqual(len(self.server.prompts),2)
    def test_develop_review_bound_and_custom_report(self):
        p=self.call('develop','Print one','-o','draft.aev','--review-rounds','1','--report','audit.md',
                    responses=['print(1)','REVISE\nAdd more tests.'])
        self.assertEqual(p.returncode,0,p.stderr);self.assertEqual(len(self.server.prompts),2)
        self.assertIn('review limit reached',(self.root/'audit.md').read_text())
        self.assertFalse((self.root/'draft.review.md').exists())
    def test_develop_no_first_draft_means_no_report(self):
        p=self.call('develop','Print one','-o','draft.aev','--attempts','1',responses=['print(bad())'])
        self.assertEqual(p.returncode,2,p.stderr)
        self.assertFalse((self.root/'draft.aev').exists())
        self.assertFalse((self.root/'draft.review.md').exists())
    def test_develop_preflight_report_conflict(self):
        self.create('draft.review.md','keep')
        p=self.call('develop','Print one','-o','draft.aev')
        self.assertNotEqual(p.returncode,0);self.assertEqual(len(self.server.prompts),0)
        self.assertEqual((self.root/'draft.review.md').read_text(),'keep')
    def test_develop_does_not_execute_and_preserves_review_evidence(self):
        p=self.call('develop','Draft a program','-o','draft.aev',
                    responses=['assert(false,"never run")','APPROVE\nAdvisory text.'])
        self.assertEqual(p.returncode,0,p.stderr)
        self.assertTrue((self.root/'draft.aev').exists())
    def test_evolve_uses_bench_context_and_avoids_noop_revisions(self):
        self.create('original.aev','print(7)')
        self.create('perf.json','{"median_ms":3.0}')
        p=self.call('evolve','original.aev','-o','new.aev','--benchmark','perf.json','--focus','memory',
                    responses=['print(7)','REVISE\nImprove allocations.','print(7)'])
        self.assertEqual(p.returncode,0,p.stderr);self.assertEqual(len(self.server.prompts),3)
        self.assertIn('3.0',self.server.prompts[1]);self.assertIn('memory',self.server.prompts[1])
        self.assertIn('revision made no source changes',(self.root/'new.review.md').read_text())
