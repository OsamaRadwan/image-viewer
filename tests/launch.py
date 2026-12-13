"""Local launch proxy. The separate test process signals after the first full off-screen paint."""
import statistics
import subprocess
import time
from pathlib import Path

root=Path(__file__).resolve().parents[1]
exe=root/'.build'/'integration.exe'
launch=[]
exits=[]
for i in range(31):
    path=fr'standard\Photo{i%6+1}.jpg'
    began=time.perf_counter()
    p=subprocess.Popen([exe,'launch',path],cwd=root,stdout=subprocess.PIPE,text=True)
    result=p.stdout.readline()
    painted=time.perf_counter()
    p.communicate(timeout=5)
    end=time.perf_counter()
    if p.returncode!=0 or result.strip()!='Painted':
        raise RuntimeError(f'Viewer failed on {path}: {result}')
    if i:
        launch.append((painted-began)*1000)
        exits.append((end-painted)*1000)
print(f'30 off-screen launches, median {statistics.median(launch):.2f} ms, p95 {sorted(launch)[28]:.2f} ms, max {max(launch):.2f} ms')
print(f'Longest exit {max(exits):.2f} ms')

