"""Exercise 10,000 directory entries without copying 20 GB of photos."""
from pathlib import Path
import subprocess
import os
import shutil

root=Path(__file__).resolve().parents[1]
fixtures=root / '.build' / 'fixtures'
# Use only program-generated corpus files on the same local NTFS volume.
stress=fixtures/'stress'
stress.mkdir(exist_ok=False)
created=[]
try:
    sources=sorted((fixtures/'standard').glob('*.jpg'))
    if len(sources)!=6:
        raise RuntimeError("Generate the six standard fixtures first.")
    for i in range(10000):
        link=stress/f'Photo{i+1}.jpg'
        if i<12:
            shutil.copyfile(sources[i%6],link)
        else:
            os.link(created[i%12],link)
        created.append(link)
    subprocess.run([root/'.build'/'integration.exe','stress'],cwd=root,check=True)
finally:
    for path in created:
        path.unlink()
    stress.rmdir()
