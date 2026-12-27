"""Generate the mixed 12,000-file ZIP used by the Windows extraction benchmark."""
import hashlib
import json
from pathlib import Path
import random
import sys
import zipfile


def generate(output):
    output.mkdir(parents=True, exist_ok=False)
    rng = random.Random(321)
    files = {}
    with zipfile.ZipFile(output / 'tiny.zip', 'x') as archive:
        for i in range(12000):
            name = f'items/{i // 120:03d}/{i:05d}.txt'
            data = rng.randbytes(512) + bytes([i % 251]) * 512
            info = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            archive.writestr(info, data, zipfile.ZIP_DEFLATED if i % 3 else zipfile.ZIP_STORED)
            files[name] = [len(data), hashlib.sha256(data).hexdigest()]
    (output / 'tiny.json').write_bytes(json.dumps(files).encode('utf8'))


if __name__ == '__main__':
    if len(sys.argv) != 2:
        raise SystemExit('Usage: python small_files.py NEW_DIRECTORY')
    generate(Path(sys.argv[1]))
