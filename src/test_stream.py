"""Large entries, mixed methods and interrupted writes against the real portable EXE."""
from pathlib import Path
from tempfile import TemporaryDirectory
import hashlib
import os
import random
import re
import struct
import sys
import subprocess
import time
import zipfile

base = Path(__file__).resolve().parents[1]
app = base / os.environ.get('FENGZIP_TEST_BIN', 'panZip.exe')
MiB = 1024 * 1024


def run(*args, ok=True, native=True):
    r = subprocess.run([app, *args], env=clean if native else None, capture_output=True, timeout=120)
    assert r.returncode == (0 if ok else 1), (args, r.returncode, r.stderr.decode('utf-16le', 'replace'))
    return r.stdout.decode()


def digest(f):
    with f.open('rb') as stream:
        state = hashlib.sha256()
        for chunk in iter(lambda: stream.read(MiB), b''):
            state.update(chunk)
        return state.digest()


with TemporaryDirectory(dir=base/'build', prefix='zip-stream-') as tmp:
    root = Path(tmp)
    blocked = root/'no-temp'
    blocked.touch()
    clean = dict(os.environ, TEMP=str(blocked), TMP=str(blocked))
    rng = random.Random(123)
    # Include dynamic and stored blocks, matches crossing 32 KiB and unaligned tail writes.
    sample = root/'大文件.zip'
    expect = hashlib.sha256()
    with zipfile.ZipFile(sample, 'w', zipfile.ZIP_DEFLATED) as z:
        z.writestr('小文件.txt', b'panZip')
        with z.open('video.bin', 'w', force_zip64=True) as out:
            for i in range(257):
                blob = rng.randbytes(MiB) if i % 41 == 0 else (bytes(range(256)) * 4096)
                out.write(blob)
                expect.update(blob)
            out.write(b'tail123')
            expect.update(b'tail123')
    run('--test', sample)
    target = root/'output'
    args = ['--resume', sample, target]
    with subprocess.Popen([app, *args], env=clean, stdout=subprocess.PIPE, stderr=subprocess.PIPE) as child:
        try:
            deadline = time.monotonic() + 40
            while time.monotonic() < deadline:
                path = next(target.glob('.panZip-*.partial/data/video.bin'), None)
                if path and path.stat().st_size >= 4*MiB:
                    break
                assert child.poll() is None, child.stderr.read()
                time.sleep(.001)
            assert child.poll() is None and path and path.exists()
        finally:
            child.kill()
            child.wait()
    assert not (target/sample.stem).exists()
    # Unflushed NTFS directory metadata may have reported the allocated size. Seed a valid
    # prefix if the process was killed before the first WriteFile.
    with zipfile.ZipFile(sample) as z, z.open('video.bin') as original:
        prefix = original.read(3*MiB + 83)
    # 主进程退出后，系统仍可能正在回收解码进程。限时验证清单锁和文件都已释放。
    deadline = time.monotonic() + 5
    while True:
        try:
            with (path.parents[1]/'task').open('rb'):
                part = path.open('r+b')
            break
        except PermissionError:
            if time.monotonic() >= deadline:
                raise
            time.sleep(.01)
    with part:
        part.truncate(0)
        part.write(prefix)
        part.seek(2*MiB + 73)
        part.write(b'corrupted')
    before = path.stat().st_ino
    other = root/'linked'
    os.link(path, other)
    run(*args, ok=False)
    assert path.read_bytes() == other.read_bytes()
    other.unlink()
    reused = run(*args)
    assert 'reused_files=1' in reused and int(re.search(r'reused_bytes=(\d+)', reused)[1]) == 2*MiB+6, reused
    saved = target/sample.stem/'video.bin'
    assert saved.stat().st_ino == before and digest(saved) == expect.digest()
    assert not list(target.glob('*.partial'))
    print('257 MiB Deflate + small ZIP, interruption, bad prefix, partial reuse, hard links PASS')
    limit, count = zipfile.ZIP64_LIMIT, zipfile.ZIP_FILECOUNT_LIMIT
    try:
        zipfile.ZIP64_LIMIT = 16384
        zipfile.ZIP_FILECOUNT_LIMIT = 2
        sample64 = root/'zip64.zip'
        with zipfile.ZipFile(sample64, 'w', zipfile.ZIP_DEFLATED) as z:
            z.writestr('a', rng.randbytes(65536))
            z.writestr('b', b'B' * 32768)
            z.writestr('c', b'C' * 262144)
        run('--test', sample64)
        run('--resume', sample64, target)
        with zipfile.ZipFile(sample64) as z:
            assert all(z.read(x) == (target/'zip64'/x).read_bytes() for x in z.namelist())
    finally:
        zipfile.ZIP64_LIMIT, zipfile.ZIP_FILECOUNT_LIMIT = limit, count
    if '--large' in sys.argv:
        with zipfile.ZipFile(sample64, 'w', zipfile.ZIP_DEFLATED, compresslevel=1) as z:
            with z.open('image.raw', 'w', force_zip64=True) as handle:
                zeros = bytes(MiB)
                for _ in range(4097):
                    handle.write(zeros)
        assert zipfile.ZipFile(sample64).infolist()[0].file_size > 2**32
        run('--test', sample64)
        print('4 GiB + 1 MiB single Deflate entry without compatibility engine PASS')
    print('ZIP64 count, sizes, offsets without compatibility engine PASS')
    stored = root/'plain.zip'
    with zipfile.ZipFile(stored, 'w') as z:
        z.write(saved, 'plain.bin')
    run('--test', stored)
    run('--extract', stored, target)
    assert digest(target/'plain.bin') == expect.digest()
    print('257 MiB Store and sector tail PASS')
    raw = sample.read_bytes()
    header = raw.index(b'PK\x01\x02')
    header = raw.index(b'PK\x01\x02', header+4)
    for label, field, delta in [('crc',16,1),('truncated',20,-1),('length',24,-1)]:
        bad = root/(label+'.zip')
        data = bytearray(raw)
        struct.pack_into('<I', data, header+field, struct.unpack_from('<I', data, header+field)[0]+delta)
        bad.write_bytes(data)
        run('--test', bad, ok=False)
        run('--extract', bad, root/label, ok=False)
        assert not list((root/label).glob('*'))
    print('bad CRC, truncated stream and size mismatch rejected before publishing PASS')
    mixed = root/'mixed.zip'
    with zipfile.ZipFile(mixed, 'w') as z:
        z.writestr('a.txt', b'plain')
        z.writestr('sub/资料.txt', b'mixed'*32000, zipfile.ZIP_BZIP2)
        z.writestr('b.bin', b'other'*65536, zipfile.ZIP_LZMA)
    run('--test', mixed, native=False)
    run('--resume', mixed, target, native=False)
    with zipfile.ZipFile(mixed) as z:
        for member in z.namelist():
            assert (target/'mixed'/member).read_bytes() == z.read(member)
    print('mixed Store, BZip2 and LZMA ZIP with resume PASS')
    # A large failed item must never become a published (even zero-length) repair entry.
    damaged = root/'recover-large.zip'
    chunk = bytes(range(256)) * 4096
    with zipfile.ZipFile(damaged, 'w') as z:
        for file, method in [('broken.bin',zipfile.ZIP_STORED), ('BROKEN.bin',zipfile.ZIP_DEFLATED)]:
            info = zipfile.ZipInfo(file)
            info.compress_type = method
            with z.open(info,'w') as out:
                for _ in range(65):
                    out.write(chunk)
        z.writestr('empty', b'')
    with damaged.open('r+b') as f:
        f.seek(30 + len('broken.bin') + MiB)
        f.write(b'X')
    before = digest(damaged)
    run('--repair', damaged, root/'repaired', native=False)
    assert digest(damaged) == before
    with zipfile.ZipFile(root/'repaired/recover-large.recover.zip') as z:
        assert sorted(z.namelist()) == ['BROKEN.bin','empty'] and z.read('empty') == b''
        with z.open('BROKEN.bin') as f:
            for _ in range(65):
                assert f.read(MiB) == chunk
            assert not f.read(1)
    print('Streaming ZIP repair skips bad CRC, keeps later name and empty file PASS')
    # Long first spans use the individual reader. The rest fit into shared read windows.
    tiny = root/'tiny.zip'
    with zipfile.ZipFile(tiny, 'w') as z:
        for i in range(257):
            info = zipfile.ZipInfo(f'条目{i}.bin')
            info.compress_type = zipfile.ZIP_DEFLATED if i % 2 else zipfile.ZIP_STORED
            with z.open(info, 'w', force_zip64=i % 5 == 0) as out:
                out.write(rng.randbytes(48000 if i < 16 else (i % 17) * 23))
        offsets = [item.header_offset for item in z.infolist()]
    run('--test', tiny)
    run('--extract', tiny, target)
    with zipfile.ZipFile(tiny) as z:
        assert all(z.read(x) == (target/tiny.stem/x).read_bytes() for x in z.namelist())
    raw = tiny.read_bytes()
    for label, i in [('method', 137), ('payload', 140), ('extra', 152)]:
        bad = root/(label+'.zip')
        data = bytearray(raw)
        head = offsets[i]
        if label == 'method':
            struct.pack_into('<H', data, head+8, zipfile.ZIP_STORED)
        elif label == 'payload':
            name, extra = struct.unpack_from('<HH', data, head+26)
            data[head+30+name+extra] ^= 1
        else:
            struct.pack_into('<H', data, head+28, 65535)
        bad.write_bytes(data)
        run('--test', bad, ok=False)
        run('--extract', bad, root/label, ok=False)
        assert not list((root/label).glob('*'))
    print('small ZIP batches, local ZIP64, empty files and invalid headers or payloads PASS')
    # 显式目录打断连续编号。同名项由父进程编号，跨批次重复使用通道和写入缓冲。
    many = root/'many.zip'
    expected = {}
    with zipfile.ZipFile(many, 'w') as z:
        for i in range(650):
            if i % 50 == 0:
                z.writestr(f'资料/{i//50}/', b'')
            name = f'资料/{i//50}/文件{i}.txt'
            expected[name] = rng.randbytes(i % 11 * 471)
            z.writestr(name, expected[name], zipfile.ZIP_DEFLATED if i % 2 else zipfile.ZIP_STORED)
        z.writestr('资料/同名.TXT', b'first')
        z.writestr('资料/同名.txt', b'last')
    expected.update({'资料/同名.TXT': b'first', '资料/同名 (2).txt': b'last'})
    run('--extract', many, target)
    actual = {p.relative_to(target).as_posix(): p.read_bytes() for p in (target/'资料').rglob('*') if p.is_file()}
    assert actual == expected
    print('Batched ZIP output across directories, repeated slots and case collisions PASS')
