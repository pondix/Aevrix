"""Synthetic gate unit tests only; fixtures are not real qualification evidence."""
import unittest
from release.gate import evaluate,PLATFORMS,host_name,VERSION,MIN_TESTS
from integration.run import CASES
D='example-test-digest'
class ReleaseGateTests(unittest.TestCase):
    def fixtures(self):
        receipts=[{'version':VERSION,'source_sha256':D,'platform':p,'compiler_host':host_name(p),'core':'passed','documentation':'passed','benchmarks':'passed','benchmark_backend':'llvm','test_count':MIN_TESTS,'skipped_tests':0,'sanitizers':{'address_undefined':'passed','leak':'passed'},'ci_run_id':'123','ci_commit':'test-commit'} for p in PLATFORMS]
        common={'version':VERSION,'source_sha256':D,'ci_run_id':'123','ci_commit':'test-commit'}
        receipts.append({**common,'connectors':{c:{'status':'passed'} for c in CASES}})
        receipts.append({**common,'docker':'passed','ai_chat':'passed','ai_embeddings':'passed'})
        review={'version':VERSION,'source_sha256':D,'ci_commit':'test-commit','reviewer':'synthetic fixture','security_review':True,'performance_review':True,'release_review':True}
        return receipts,review
    def check(self,r,review,package=True):
        return evaluate(r,D,review,'123','test-commit',package)['production_gate']
    def test_denies_empty_evidence(self):self.assertEqual(self.check([],None),'blocked')
    def test_complete_fixture(self):
        r,v=self.fixtures();self.assertEqual(self.check(r,v),'approved')
    def test_skipped_test_denied(self):
        r,v=self.fixtures();r[0]['skipped_tests']=1;self.assertEqual(self.check(r,v),'blocked')
    def test_wrong_architecture_denied(self):
        r,v=self.fixtures();r[0]['compiler_host']='wrong';self.assertEqual(self.check(r,v),'blocked')
    def test_wrong_commit_denied(self):
        r,v=self.fixtures();r[0]['ci_commit']='other';self.assertEqual(self.check(r,v),'blocked')
    def test_unreproduced_benchmark_denied(self):
        r,v=self.fixtures();r[0]['benchmarks']='not_run';self.assertEqual(self.check(r,v),'blocked')
    def test_missing_connector_denied(self):
        r,v=self.fixtures();r[-2]['connectors'].pop('mysql');self.assertEqual(self.check(r,v),'blocked')
    def test_no_live_ai_denied(self):
        r,v=self.fixtures();r[-1]['ai_embeddings']='not_run';self.assertEqual(self.check(r,v),'blocked')
    def test_review_and_package_required(self):
        r,v=self.fixtures();self.assertEqual(self.check(r,None),'blocked');self.assertEqual(self.check(r,v,False),'blocked')

    def test_local_summary_does_not_confuse_global_readiness(self):
        from qualify import local_failed,local_summary
        receipts,_=self.fixtures();local=receipts[0].copy()
        local['production_gate']='blocked';local['blockers']=['other native targets missing']
        self.assertFalse(local_failed(local))
        self.assertIn('Local qualification: PASSED',local_summary(local))
        self.assertNotIn('blocked',local_summary(local))
        local['skipped_tests']=1
        self.assertTrue(local_failed(local))
        self.assertIn('Local qualification: FAILED',local_summary(local))
