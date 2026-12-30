"""Reproduce the included native-versus-Python check-only latency measurement."""
import subprocess,sys,time,random,statistics,json,platform
from pathlib import Path
root=Path(__file__).resolve().parents[1]
commands={'Native compiler':[str(root/'bin'/('aevc.exe' if sys.platform=='win32' else 'aevc'))],'Python reference':[sys.executable,str(root/'aevc-reference')]}
results={}
for file in ['examples/project/main.aev','examples/analytics.aev','examples/maps.aev','examples/stdlib.aev']:
    measurements={k:[] for k in commands};rng=random.Random(741)
    for name,c in commands.items():subprocess.run(c+['check',file],cwd=root,check=True,capture_output=True)
    for _ in range(25):
        order=list(commands);rng.shuffle(order)
        for n in order:
            t=time.perf_counter_ns();p=subprocess.run(commands[n]+['check',file],cwd=root,check=True,capture_output=True);elapsed=time.perf_counter_ns()-t
            assert p.stdout.strip()==b'OK'
            measurements[n].append(elapsed/1e6)
    med={k:round(statistics.median(v),6) for k,v in measurements.items()}
    results[file]={'median_ms':med,'speedup':round(med['Python reference']/med['Native compiler'],3)}
report={'platform':platform.platform(),'rounds':25,'method':'Fresh process per invocation; randomized order; check-only command includes process startup, parsing, type checking and C generation, not external C optimizer/linker. Both validated output.','results':results}
print(json.dumps(report,indent=2))
