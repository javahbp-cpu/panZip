"""Verify native 7Z paths without allowing the Windows fallback engine to start."""
import os
import random
import struct
import zlib
import subprocess
import tempfile
from pathlib import Path

base = Path(__file__).resolve().parents[1]
app = base / os.environ.get('FENGZIP_TEST_BIN', 'panZip.exe')
encoder = base / 'build/7zip-26.06/7z.exe'

def tree(folder):
    return {p.relative_to(folder): p.read_bytes() if p.is_file() else None
            for p in folder.rglob('*')}

with tempfile.TemporaryDirectory(dir=base/'build') as work:
    root = Path(work)
    # TEMP 和 TMP 指向普通文件。需要释放 7z.exe 的操作会失败。
    blocked = root/'blocked'
    blocked.touch()
    env = dict(os.environ, TMP=str(blocked), TEMP=str(blocked),
               PATH=str(Path(os.environ['SystemRoot'])/'System32'))
    def check(args, ok=True, native=True):
        r = subprocess.run([app, *args], cwd=root, env=env if native else None,
                           capture_output=True, timeout=60)
        assert r.returncode == (0 if ok else 1), (args, r.stderr.decode('utf-16le', errors='replace'))

    src = root/'素材 & 🌿'
    (src/'空目录').mkdir(parents=True)
    (src/'zero').touch()
    (src/'中文.txt').write_bytes('panZip\n'.encode()*205000)
    (src/'binary.exe').write_bytes(app.read_bytes()[:310000])
    (src/'data.bin').write_bytes(random.Random(42).randbytes(140000))
    (src/'repeat.bin').write_bytes(bytes(range(251))*700)
    expected = tree(src)
    for tag, opts in [
        ('default', []), ('copy', ['-mx0']), ('plain', ['-mhc=off']),
        ('lzma', ['-m0=LZMA:d=64k:lc=2:lp=1:pb=1']),
        ('lzma2', ['-m0=LZMA2:d=64k']), ('non-solid', ['-ms=off']),
        ('solid', ['-m0=LZMA2', '-ms=on', '-mf=off']),
        ('bcj2', ['-mx9']), ('delta', ['-m0=Delta:4','-m1=LZMA']),
        ('bcj', ['-m0=BCJ','-m1=LZMA2']), ('arm', ['-m0=ARM','-m1=LZMA2']),
        ('thumb', ['-m0=ARMT','-m1=LZMA2']), ('arm64', ['-m0=ARM64','-m1=LZMA2']),
        ('fallback', ['-m0=PPMd'])
    ]:
        arc = root/(tag+'.7z')
        subprocess.run([encoder, 'a', '-bso0', *opts, arc, src.name],
                       cwd=root, check=True, timeout=60)
        target = root/tag
        fallback = tag == 'fallback'
        check(['--test',arc], ok=not fallback)
        check(['--extract',arc,target], native=not fallback)
        assert tree(target/src.name) == expected, tag
        print('7Z',tag,'PASS')
    data = (root/'copy.7z').read_bytes()
    for i in [9, 32, len(data)-3]:
        bad = bytearray(data)
        bad[i] ^= 1
        broken = root/'broken.7z'
        broken.write_bytes(bad)
        check(['--extract',broken,root/'out'],ok=False)
        assert not tree(root/'out')
    broken.write_bytes(data[:-1])
    check(['--test',broken],ok=False)
    # 保留合法的两层头部 CRC，确认是路径校验拒绝了父目录。
    plain = bytearray((root/'plain.7z').read_bytes())
    offset = 32 + struct.unpack_from('<Q',plain,12)[0]
    name = 'binary.exe'.encode('utf-16le')
    assert name in plain[offset:]
    plain[offset:] = plain[offset:].replace(name,'../bad.exe'.encode('utf-16le'))
    struct.pack_into('<I',plain,28,zlib.crc32(plain[offset:]))
    struct.pack_into('<I',plain,8,zlib.crc32(plain[12:32]))
    broken.write_bytes(plain)
    check(['--extract',broken,root/'out'],ok=False)
    assert not tree(root/'out') and not (root/'bad.exe').exists()
    print('7Z header, payload CRC, truncation, path validation and cleanup PASS')
