"""Windows CLI tests against an actual panZip binary, no test hooks."""
import os
from pathlib import Path
import re
import subprocess
import tempfile
import time
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED

base = Path(__file__).resolve().parents[1]
binary = base / os.environ.get('FENGZIP_TEST_BIN', 'panZip.exe')


def run(*args, ok=True):
    result = subprocess.run([binary, *args], capture_output=True, timeout=60)
    error = result.stderr.decode('utf-16le', errors='replace')
    assert (result.returncode == 0) == ok, (args, result.returncode, error)
    return result.stdout.decode() if ok else error


def verify(archive, output):
    with ZipFile(archive) as z:
        files = [name for name in z.namelist() if not name.endswith('/')]
        assert len(files) == sum(p.is_file() for p in output.rglob('*'))
        for name in files:
            assert (output / name).read_bytes() == z.read(name), name
        assert (output / '空目录').is_dir()


with tempfile.TemporaryDirectory(dir=base / 'build') as work:
    root = Path(work)
    archive, dest = root / '中断 测试.zip', root / '输出'
    with ZipFile(archive, 'w') as z:
        z.writestr('空目录/', b'')
        z.writestr('empty', b'')
        for n in range(2200):
            z.writestr(f'资料/{n}.bin', bytes([n % 251]) * 32768,
                       ZIP_DEFLATED if n % 4 else ZIP_STORED)
    args = ['--threads=1', '--resume', archive, dest]
    # Kill only our own CLI child after some output is on disk.
    with subprocess.Popen([binary, *args], stdout=subprocess.PIPE, stderr=subprocess.PIPE) as child:
        try:
            deadline = time.monotonic() + 30
            while True:
                assert time.monotonic() < deadline and child.poll() is None, 'no partial data'
                partial = next(dest.glob('.panZip-*.partial'), None)
                if partial and (partial / 'data/资料/20.bin').exists():
                    break
                time.sleep(.001)
            assert '正在使用' in run(*args, ok=False)
        finally:
            child.kill()
            child.wait()
    data = partial / 'data'
    assert not (dest / archive.stem).exists()
    cached = data / '资料/1.bin'
    unchanged = data / '资料/2.bin'
    identity = unchanged.stat().st_ino
    foreign = data / 'personal.txt'
    foreign.write_bytes(b'keep')
    assert '其他文件' in run(*args, ok=False)
    assert foreign.read_bytes() == b'keep'
    foreign.unlink()
    hard = root / 'hardlink'
    os.link(cached, hard)
    assert '链接' in run(*args, ok=False)
    hard.unlink()
    # Even if a replacement keeps the size and timestamp, its entry list must match.
    original = archive.read_bytes()
    stamp = archive.stat()
    archive.write_bytes(original.replace(b'empty', b'other'))
    os.utime(archive, ns=(stamp.st_atime_ns, stamp.st_mtime_ns))
    assert '已改变' in run(*args, ok=False)
    archive.write_bytes(original)
    os.utime(archive, ns=(stamp.st_atime_ns, stamp.st_mtime_ns))
    cached.write_bytes(b'X' * cached.stat().st_size)
    (data / '资料/3.bin').write_bytes(b'truncated')
    existing = dest / archive.stem
    existing.mkdir()
    (existing / 'mine.txt').write_bytes(b'keep')
    result = run('--threads=4', '--resume', archive, dest)
    reused = int(re.search(r'reused_files=(\d+)', result)[1])
    assert 'zip_workers=4' in result and 10 < reused < 2200, result
    output = dest / (archive.stem + ' (2)')
    assert (output / '资料/2.bin').stat().st_ino == identity
    assert not partial.exists() and (existing / 'mine.txt').read_bytes() == b'keep'
    verify(archive, output)
    print(f'interrupt, lock, CRC, size, links, changed ZIP, collision PASS ({reused} reused)')
    normal = root / '普通'
    run('--extract', archive, normal)
    verify(archive, normal / archive.stem)
    assert not list(normal.glob('*.partial'))
    small = root / 'single.zip'
    with ZipFile(small, 'w') as z:
        z.writestr('one.txt', b'data')
    assert 'reused_files=0' in run('--resume', small, dest)
    assert (dest / 'one.txt').read_bytes() == b'data' and not list(dest.glob('*.partial'))
    seven = root / 'input.7z'
    run('--pack', seven, small)
    assert '普通 ZIP' in run('--resume', seven, dest, ok=False)
    print('standard extraction, single item, unsupported format PASS')

    # 在支持稀疏文件的卷上跨过大包阈值，不实际写满 2 GiB。
    import ctypes
    import msvcrt
    from unittest.mock import patch
    chunked = root / '分块.zip'
    with chunked.open('w+b') as stream:
        returned = ctypes.c_uint32()
        sparse = ctypes.windll.kernel32.DeviceIoControl(
            ctypes.c_void_p(msvcrt.get_osfhandle(stream.fileno())), 0x900C4,
            None, 0, None, 0, ctypes.byref(returned), None)
        if sparse:
            stream.seek((2 << 30) + 1)
            # 目录偏移仍在 ZIP32 范围内，避免 Python 在 2 GiB 提前切换到 ZIP64。
            with patch('zipfile.ZIP64_LIMIT', (1 << 32) - 1), ZipFile(stream, 'w') as z:
                z.writestr('空目录/', b'')
                z.writestr('first', b'first')
                z.writestr('deflate', b'chunked!' * (8 << 20) + b'end', ZIP_DEFLATED)
                z.writestr('store', b'store' * (2 << 20), ZIP_STORED)
    if sparse:
        output = root / 'chunk-test'
        args = ['--threads=1', '--resume', chunked, output]
        with subprocess.Popen([binary, *args], stdout=subprocess.PIPE, stderr=subprocess.PIPE) as child:
            try:
                deadline = time.monotonic() + 30
                while True:
                    assert time.monotonic() < deadline and child.poll() is None, 'missed partial write'
                    partial = next(output.glob('.panZip-*.partial'), None)
                    if partial:
                        item = partial / 'data/deflate'
                        if item.exists() and item.stat().st_size > 0:
                            break
                    time.sleep(.001)
            finally:
                child.kill()
                child.wait()
        # 映射文件可能提前具有最终长度，必须通过 CRC 判断是否已完成。
        assert item.read_bytes() != b'chunked!' * (8 << 20) + b'end'
        assert 'reused_files=1' in run(*args).splitlines()
        verify(chunked, output / chunked.stem)
        assert not partial.exists()
        print('8 MiB chunk interruption, partial file retry, Store and Deflate PASS')
