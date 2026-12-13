"""Hash-pinned CC0 camera originals from raw.pixls.us. Keep photos out of Git and dist."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import argparse
import hashlib
import json
import re
import subprocess

base=Path(__file__).resolve().parents[1]
cache=base/'.build/camera-originals'
samples=json.loads((base/'tests/camera-samples.json').read_text(encoding='utf8'))
parser=argparse.ArgumentParser()
parser.add_argument('--verify-only',action='store_true',help='Fail if any cached file changed')
args=parser.parse_args()
cache.mkdir(exist_ok=True)

def verified(path,expected):
    if not path.is_file():
        return False
    with path.open('rb') as file:
        return hashlib.file_digest(file,'sha256').hexdigest()==expected

def prepare(item):
    suffix,num=item['ext'],item['id']
    url=item['url']
    if not (re.fullmatch('[a-z0-9]+',suffix) and isinstance(num,int)
            and url.startswith(f'https://raw.pixls.us/getfile.php/{num}/nice/')):
        raise ValueError('Invalid camera manifest entry')
    path=cache/f'{num}.{suffix}'
    if not verified(path,item['sha']):
        if args.verify_only or path.exists():
            raise ValueError(f'{path.name} missing or changed. Check the cached file before retrying.')
        print(f'Getting {item["name"]}',flush=True)
        partial=path.with_suffix('.part')
        subprocess.run(['curl.exe','-fsSL','--proto','=https','--proto-redir','=https',
                        '--max-time','300','--max-filesize','134217728','--retry','2',
                        '-o',str(partial),url],check=True)
        if not verified(partial,item['sha']):
            raise ValueError(f'Incorrect digest for {path.name}')
        partial.rename(path)
    return f'{suffix} {num} {item["width"]} {item["height"]} {int(item.get("preview",False))}\n'

with ThreadPoolExecutor(max_workers=3) as pool:
    rows=list(pool.map(prepare,samples))
if not args.verify_only:
    (base/'.build/camera-matrix.txt').write_text(''.join(rows),encoding='ascii')
print(f'Checked SHA-256 for {len(rows)} camera originals.')
