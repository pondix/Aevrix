"""Build configuration must never alter basic semantics or replace failed outputs."""
import subprocess,sys,tempfile,unittest
from pathlib import Path
from compiler_cmd import compiler_command

ROOT=Path(__file__).resolve().parents[1]
class BuildControls(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup)
        self.d=Path(self.tmp.name)
        self.src=self.d/'program.aev'
        self.src.write_text('print(json_string(json_get("{\\"answer\\":\\"ok\\"}","answer")))\n')
        self.exe=self.d/('program.exe' if sys.platform=='win32' else 'program')
    def call(self,*args):
        return subprocess.run([*compiler_command(),*map(str,args)],capture_output=True,text=True,timeout=120)
    def test_parallel_build_and_optimization_levels(self):
        for opt in (0,1,2,3):
            with self.subTest(opt=opt):
                p=self.call('run',self.src,'--opt-level',opt,'--build-jobs',3,'--profile-build')
                self.assertEqual(p.returncode,0,p.stderr)
                self.assertEqual(p.stdout,'ok\n')
                self.assertIn(f'opt_level={opt} build_jobs=3',p.stderr)
                self.assertIn('frontend_ms=',p.stderr)
    def test_hybrid_llvm_with_parallel_build(self):
        src=self.d/'hybrid.aev';src.write_text('let a=mix([1,2,3],[3,2,1])\nprint(sum(a))\n')
        for opt in (0,2):
            p=self.call('run',src,'--kernels',ROOT/'examples/maps.aev','--backend','llvm','--opt-level',opt,'--build-jobs',2)
            self.assertEqual(p.returncode,0,p.stderr)
            self.assertEqual(p.stdout,'12\n')
    def test_option_validation_and_failed_output_preserved(self):
        for opts in (('--opt-level','4'),('--build-jobs','0'),('--build-jobs','17'),('--sanitize','--opt-level','2')):
            p=self.call('build',self.src,'-o',self.exe,*opts)
            self.assertNotEqual(p.returncode,0)
        self.exe.write_bytes(b'old output')
        p=self.call('build',self.src,'-o',self.exe,'--build-jobs',2,'--cc','aevrix-nonexistent-cc-test')
        self.assertNotEqual(p.returncode,0)
        self.assertEqual(self.exe.read_bytes(),b'old output')
