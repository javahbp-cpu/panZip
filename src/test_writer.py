"""Exercise Windows native writers with TEMP unavailable and independent readers."""
from pathlib import Path
from tempfile import TemporaryDirectory
import ctypes
import hashlib
import os
import random
import subprocess
import sys
import time
import zipfile

base = Path(__file__).resolve().parents[1]
exe = base / os.environ.get('FENGZIP_TEST_BIN', 'panZip.exe')
tool = base/'build/7zip-26.06-norar/7z.exe'
MiB = 1 << 20


def native(*args, ok=True, timeout=180):
    start = time.perf_counter()
    with subprocess.Popen([exe, *args], env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE) as proc:
        try:
            _, err = proc.communicate(timeout=timeout)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()
            raise
        assert proc.returncode == (0 if ok else 1), (args, err.decode('utf-16le', 'replace'))
        if '--large' in sys.argv and args[0] == '--pack':
            counters = (ctypes.c_size_t * 10)()
            size = ctypes.sizeof(counters)
            if ctypes.windll.psapi.GetProcessMemoryInfo(ctypes.c_void_p(int(proc._handle)), ctypes.byref(counters), size):
                print(args[1].name, 'pack', round(time.perf_counter()-start, 2), 's; peak working set',
                      round(counters[1]/MiB, 2), 'MiB')


def digest(reader):
    h = hashlib.sha256()
    for data in iter(lambda: reader.read(MiB), b''):
        h.update(data)
    return h.digest()


def verify(path):
    native('--test', path)
    p = subprocess.run([tool, 't', '-bb0', path], capture_output=True, timeout=180)
    assert p.returncode == 0, (p.stdout[-800:], p.stderr[-800:])


with TemporaryDirectory(prefix='native-write-', dir=base/'build') as temporary:
    root = Path(temporary)
    blocked = root/'blocked'
    blocked.touch()
    env = dict(os.environ, TMP=str(blocked), TEMP=str(blocked))
    rng = random.Random(50)
    source = root/'项目 🌱.bin'
    with source.open('wb') as f:
        for i in range(65):
            block = [b'abcd'*(MiB//4), rng.randbytes(MiB),
                     rng.randbytes(MiB//2) + bytes(MiB//2),
                     (rng.randbytes(1923)*600)[:MiB]][i % 4]
            f.write(block)
        f.write(b'zip-tail')
    tail = root/'尾部.txt'
    tail.write_bytes(b'complete')
    with source.open('rb') as f:
        expected = digest(f)
    path = root/'stream.zip'
    native('--pack', path, source, tail)
    verify(path)
    with zipfile.ZipFile(path) as z:
        assert z.getinfo(source.name).compress_type == 8
        assert z.getinfo(source.name).extract_version == 20
        with z.open(source.name) as f:
            assert digest(f) == expected
        assert z.read(tail.name) == tail.read_bytes()
    native('--extract', path, root/'unpacked')
    with (root/'unpacked/stream'/source.name).open('rb') as f:
        assert digest(f) == expected
    print('ZIP streaming: 65 MiB, mixed block types, unaligned tail, Python + 7-Zip PASS')
    if '--large' in sys.argv:
        large = root/'large.bin'
        large.touch()
        subprocess.run(['fsutil.exe', 'sparse', 'setflag', large], check=True, capture_output=True)
        with large.open('r+b') as f:
            f.seek((1 << 32) + MiB - 1)
            f.write(b'x')
        assert large.stat().st_file_attributes & 0x200  # FILE_ATTRIBUTE_SPARSE_FILE
        path = root/'zip64.zip'
        native('--pack', path, large, tail)
        verify(path)
        with zipfile.ZipFile(path) as z:
            assert z.getinfo(large.name).file_size == (1 << 32) + MiB
            assert z.getinfo(large.name).extract_version == 45
            with z.open(large.name) as stream, large.open('rb') as f:
                assert digest(stream) == digest(f)
            assert z.read(tail.name) == tail.read_bytes()
        print('ZIP64 native size: 4 GiB + 1 MiB, sparse input + small file, independent SHA-256 PASS')
        layout = root/'layout.zip'
        subprocess.run([base/'build/v11/pro.exe', '--zip64-layout', layout], check=True, timeout=90)
        assert layout.stat().st_file_attributes & 0x200
        verify(layout)
        with zipfile.ZipFile(layout) as z:
            assert len(z.infolist()) == 65536
            assert z.getinfo('65535.txt').header_offset > 2**32
            assert z.read('65535.txt') == b'tail'
        print('ZIP64 native central directory: 65536 entries, large offset and tail PASS')
