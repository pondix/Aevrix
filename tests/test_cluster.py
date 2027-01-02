"""Native cluster coordinator and real worker processes; no fake network evidence."""
import subprocess, sys, tempfile, unittest, struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT))
from compiler_cmd import compiler_command
class ClusterTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory();cls.addClassCleanup(cls.tmp.cleanup);cls.d=Path(cls.tmp.name)
        cls.src=ROOT/'examples/distributed.aev';cls.workers={}
        for kernel,backend in [('revenue','llvm'),('above_limit','c'),('scale','llvm')]:
            path=cls.d/(kernel+('.exe' if sys.platform=='win32' else ''))
            cls.invoke('build',cls.src,'--kernel',kernel,'-o',path,'--backend',backend)
            cls.workers[kernel]=path
    @classmethod
    def invoke(cls,*args,ok=True):
        p=subprocess.run([*compiler_command(),'cluster',*map(str,args)],capture_output=True,text=True,timeout=120)
        if ok and p.returncode:raise AssertionError(p.stdout+p.stderr)
        if not ok and p.returncode==0:raise AssertionError('unexpected success')
        return p
    def file(self,name,values):
        path=self.d/name;path.write_bytes(struct.pack('<'+'Q'*len(values),*values));return path
    def command(self,kernel,*args,worker=None,ok=True):
        return self.invoke('run',self.src,'--kernel',kernel,'--worker',worker or self.workers[kernel],
            '--node','local','--node','local','--node','local','--chunk-rows','7',*args,ok=ok)
    def test_partitioned_reduction(self):
        a=list(range(35));b=[(1<<64)-i-1 for i in a]
        p=self.command('revenue','--input',self.file('a',a),'--input',self.file('b',b))
        self.assertEqual(int(p.stdout),sum(x*y for x,y in zip(a,b))%2**64)
    def test_partitioned_count_and_empty(self):
        p=self.command('above_limit','--input',self.file('count',range(31)),'--scalar','17')
        self.assertEqual(p.stdout,'13\n')
        p=self.command('above_limit','--input',self.file('empty',[]),'--scalar','17')
        self.assertEqual(p.stdout,'0\n')
    def test_map_order_and_pack_round_trip(self):
        text=self.d/'text';text.write_text('1 2\n3 4\n5')
        packed=self.d/'packed';out=self.d/'map'
        self.invoke('pack',text,'-o',packed)
        self.command('scale','--input',packed,'--scalar','3','--output',out)
        self.assertEqual(self.invoke('unpack',out).stdout,'3\n6\n9\n12\n15\n')
        a=list(range(61));self.command('scale','--input',self.file('map-input',a),'--scalar','5','--output',out)
        self.assertEqual(list(struct.unpack('<'+'Q'*len(a),out.read_bytes())),[x*5 for x in a])
        self.assertEqual(list(self.d.glob('.aevc-*')),[], 'cluster left temporary response files behind')
    def test_wrong_worker_preserves_existing_output(self):
        src=self.file('wrong-data',[1,2,3]);out=self.d/'existing';out.write_bytes(b'old')
        self.command('scale','--input',src,'--scalar','3','--output',out,worker=self.workers['above_limit'],ok=False)
        self.assertEqual(out.read_bytes(),b'old')
        self.assertEqual(list(self.d.glob('.aevc-*')),[], 'failed cluster left temporary files behind')
    def test_invalid_inputs_and_unsupported_reduction(self):
        src=self.file('short',[1,2]);other=self.file('long',[1,2,3])
        self.command('revenue','--input',src,'--input',other,ok=False)
        self.command('scale','--input',src,'--scalar','2','--output',src,ok=False)
        self.invoke('build',ROOT/'examples/analytics.aev','--kernel','moments','-o',self.d/'forbidden',ok=False)
        self.invoke('build',ROOT/'examples/analytics.aev','--kernel','dot','-o',self.d/'forbidden',ok=False)
if __name__=='__main__':unittest.main()
