#!/usr/bin/env python3
"""Verify every file listed in the release manifest (SHA-256)."""
from pathlib import Path
import hashlib
ROOT=Path(__file__).resolve().parent
def main():
    manifest=ROOT/'SHA256SUMS.txt';count=0
    for line in manifest.read_text(encoding='utf-8').splitlines():
        digest,name=line.split('  ',1);p=(ROOT/name).resolve()
        if ROOT not in p.parents or not p.is_file(): raise SystemExit(f'Missing or invalid: {name}')
        actual=hashlib.sha256(p.read_bytes()).hexdigest()
        if actual!=digest: raise SystemExit(f'Checksum mismatch: {name}')
        count+=1
    print(f'Verified {count} release files')
if __name__=='__main__':main()
