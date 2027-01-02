"""Paired timings retain round order and enforce output correctness."""
import unittest
from bench.run import measure,paired_comparison,summarize_samples

class BenchmarkPairing(unittest.TestCase):
    def test_paired_speedup_and_dispersion(self):
        # Ratio of independent medians is not the median of matched ratios.
        result=paired_comparison({'Aevrix':[1.,2.,8.],'C hand-fused':[2.,6.,4.]},'Aevrix','C hand-fused')
        self.assertEqual(result['median_ratio'],2.)
        self.assertEqual(result['paired_median_speedup'],2.)
        self.assertEqual(result['paired_q1'],1.25)
        self.assertEqual(result['paired_q3'],2.5)
        with self.assertRaises(ValueError):
            paired_comparison({'Aevrix':[0.,1.,1.],'C':[1.,1.,1.]},'Aevrix','C')

    def test_fastest_variant_and_matching(self):
        report=summarize_samples({'Aevrix':[5.,5.,5.],'Aevrix 4 workers':[2.,2.,2.],
            'C hand-fused':[3.,3.,3.],'C reused 4 workers':[1.,1.,1.],
            'Previous Aevrix':[6.,6.,6.],'Previous Aevrix 4 workers':[4.,4.,4.]})
        self.assertEqual(report['comparisons']['vs_c']['candidate'],'Aevrix 4 workers')
        self.assertEqual(report['comparisons']['vs_c']['baseline'],'C reused 4 workers')
        self.assertEqual(report['comparisons']['vs_previous']['paired_median_speedup'],2.)
        self.assertEqual(report['matched_previous']['Aevrix']['paired_median_speedup'],1.2)
        self.assertEqual(report['samples_ms']['Aevrix'],[5.,5.,5.])

    def test_measure_verifies_every_timed_call(self):
        report=measure({'Aevrix':lambda:(0,42),'C strict':lambda:(0,42)},3,42)
        self.assertEqual(report['checksum'],42)
        self.assertEqual(len(report['samples_ms']['Aevrix']),3)
        n=iter([42,42,42,43])
        with self.assertRaisesRegex(RuntimeError,'timed output mismatch'):
            measure({'Aevrix':lambda:(0,next(n)),'C strict':lambda:(0,42)},3,42)
        with self.assertRaisesRegex(RuntimeError,'warm-up'):
            measure({'Aevrix':lambda:(1,42)},3,42)
