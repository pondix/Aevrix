"""Opt-in paired benchmark: independent output validation and no implicit execution."""
import json
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
SCRIPT=ROOT/'bench/compare_programs.py'

class ProgramComparison(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup)
        self.root=Path(self.tmp.name)
        self.original=self.root/'old.aev';self.candidate=self.root/'new.aev'
        self.original.write_text('print(arg(1))\n',encoding='utf-8')
        self.candidate.write_text('let value=arg(1)\nprint(value)\n',encoding='utf-8')
        self.cases=self.root/'cases.json'
        self.cases.write_text(json.dumps([{'name':'one','args':['one'],'stdout':'one\n'},
                                         {'name':'two','args':['two']}]),encoding='utf-8')
    def call(self,*args,trust=True):
        return subprocess.run([sys.executable,str(SCRIPT),str(self.original),str(self.candidate),'--cases',str(self.cases),'--rounds','3',*(['--trust-code'] if trust else []),*map(str,args)],
                              cwd=self.root,capture_output=True,text=True,timeout=90)
    def test_checked_paired_measurement(self):
        p=self.call('--json',self.root/'evidence.json')
        self.assertEqual(p.returncode,0,p.stderr)
        data=json.loads(p.stdout);self.assertEqual(data,json.loads((self.root/'evidence.json').read_text()))
        self.assertEqual(len(data['results']),2)
        self.assertEqual(data['results'][0]['stdout_sha256'],hashlib.sha256(b'one\n').hexdigest())
        for r in data['results']:
            self.assertTrue(r['output_equivalent_for_tested_runs'])
            self.assertGreater(r['speedup_original_over_candidate'],0)
            self.assertEqual(len(r['sample_ms']['original']),3)
    def test_reject_different_output(self):
        self.candidate.write_text('print("different")\n')
        p=self.call('--json',self.root/'report.json')
        self.assertNotEqual(p.returncode,0);self.assertFalse((self.root/'report.json').exists())
        self.assertIn('did not match expected bytes',p.stderr)
    def test_incorrect_crlf_expectation_rejected(self):
        # The runtime sets stdout to binary mode on Windows, so print emits LF
        # on every supported platform. Preserve the comparator's byte checks.
        self.cases.write_text(json.dumps([{'name':'one','args':['one'],'stdout':'one\r\n'}]),encoding='utf-8')
        p=self.call('--json',self.root/'report.json')
        self.assertNotEqual(p.returncode,0)
        self.assertFalse((self.root/'report.json').exists())
        self.assertIn('stdout did not match expected bytes',p.stderr)
    def test_requires_execution_consent(self):
        p=self.call(trust=False)
        self.assertNotEqual(p.returncode,0);self.assertIn('--trust-code is required',p.stderr)
    def test_refuses_existing_report_and_bad_cases(self):
        pth=self.root/'report.json';pth.write_text('keep')
        self.assertNotEqual(self.call('--json',pth).returncode,0)
        self.assertEqual(pth.read_text(),'keep')
        self.cases.write_text('[{"args":[123]}]')
        p=self.call();self.assertNotEqual(p.returncode,0);self.assertIn('invalid args',p.stderr)
