"""Generate real LZMA2 containers, with no fallback, then verify using two readers."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import random
import struct
import subprocess
import zlib

base = Path(__file__).resolve().parents[1]
app = base / os.environ.get('FENGZIP_TEST_BIN', 'panZip.exe')
reader = base/'build/7zip-26.06-norar/7z.exe'


def native(*args, ok=True):
    p = subprocess.run([app, *args], env=env, capture_output=True, timeout=120)
    assert p.returncode == (0 if ok else 1), (args, p.returncode, p.stderr.decode('utf-16le', 'replace'))


def tree(folder):
    return {item.relative_to(folder): item.read_bytes() if item.is_file() else None for item in folder.rglob('*')}


def check(folder, name, compressed=True):
    path = root/(name+'.7z')
    native('--pack', path, folder)
    raw = path.read_bytes()
    assert raw.startswith(b'7z\xbc\xaf\x27\x1c\x00')
    crc, offset, length, check = struct.unpack_from('<IQQI', raw, 8)
    assert zlib.crc32(raw[12:32]) == crc
    assert 32+offset+length == len(raw) and zlib.crc32(raw[32+offset:]) == check
    listing = subprocess.run([reader, 'l', '-slt', '-sccUTF-8', path], capture_output=True, check=True)
    if compressed:
        assert b'LZMA2' in listing.stdout, listing.stdout[:600]
    subprocess.run([reader, 't', path], capture_output=True, check=True, timeout=90)
    native('--test', path)
    independent = root/('other-'+name)
    subprocess.run([reader, 'x', '-y', '-o'+str(independent), path], capture_output=True, check=True, timeout=90)
    target = root/('out-'+name)
    native('--extract', path, target)
    assert tree(independent/folder.name) == tree(target/folder.name) == tree(folder)
    print('Independent 7-Zip + panZip', name, len(raw), 'bytes PASS', flush=True)
    return path


with TemporaryDirectory(dir=base/'build', prefix='seven-write-') as tmp:
    root = Path(tmp)
    blocked = root/'blocked'
    blocked.touch()
    env = dict(os.environ, TMP=str(blocked), TEMP=str(blocked))
    sample = root/'资料 🌱'
    sample.mkdir()
    (sample/'empty').mkdir()
    (sample/'零.txt').touch()
    check(sample, 'empty', False)
    (sample/'零.txt').write_bytes(b'z')
    check(sample, 'single')
    (sample/'重复.txt').write_bytes('年度预算和月度计划\n'.encode()*100000)
    simple = check(sample, 'repeated')
    assert simple.stat().st_size < 65536
    rng = random.Random(33)
    folder = root/'mixed'
    folder.mkdir()
    with (folder/'blob.bin').open('wb') as f:
        for _ in range(5):
            random_bytes = rng.randbytes(324783)
            f.write(random_bytes + random_bytes + bytes(24266) + rng.randbytes(1100000))
        f.write(bytes(range(255))*7260)
    check(folder, 'multi-block')
    for i in range(340):
        n = [0, 1, 2, 3, 4, 127, 128, 255, 272, 273, 274, 8191, 16384, 65535, 65536, 65537][i % 16]
        data = rng.randbytes(n) if i % 3 == 0 else bytes([i%256])*n
        (sample/(f'{i}-混合.bin')).write_bytes(data)
    many = check(sample, 'many')
    raw = bytearray(many.read_bytes())
    raw[35] ^= 1
    broken = root/'broken.7z'
    broken.write_bytes(raw)
    native('--extract', broken, root/'failed', ok=False)
    assert not list((root/'failed').glob('*'))
    print('7Z native empty items, small solid groups, random blocks and CRC cleanup PASS')
