"""Verify native RAR extraction against independently decoded test fixtures."""
import hashlib
import os
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path

base = Path(__file__).resolve().parents[1]
app = base / os.environ.get('FENGZIP_TEST_BIN', 'panZip.exe')
reference = base / 'build/7zip-26.06/7z.exe'


def sample(suffix):
    return base / 'build/v11' / ('test_read_format_rar' + suffix + '.rar')


def tree(root):
    return {p.relative_to(root).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            if p.is_file() else None for p in root.rglob('*')}


def vint(n):
    out = bytearray()
    while n >= 128:
        out.append(128 | (n & 127))
        n >>= 7
    out.append(n)
    return bytes(out)


def block(data):
    field = vint(len(data)) + data
    return struct.pack('<I', zlib.crc32(field)) + field


def stored(name, data):
    encoded = name.encode()
    return block(bytes([2, 2]) + vint(len(data)) + b'\x04' + vint(len(data)) +
                 b'\x20' + struct.pack('<I', zlib.crc32(data)) + b'\0\0' +
                 vint(len(encoded)) + encoded) + data


with tempfile.TemporaryDirectory(dir=base/'build') as work:
    root = Path(work)
    # 主进程无法释放兼容引擎。7-Zip 只在独立的对照进程使用。
    blocked = root/'blocked'
    blocked.touch()
    env = dict(os.environ, TMP=str(blocked), TEMP=str(blocked),
               PATH=str(Path(os.environ['SystemRoot'])/'System32'))

    def run(*args, ok=True, native=True):
        result = subprocess.run([app, *args], capture_output=True, timeout=40,
                                env=env if native else None)
        assert result.returncode == (0 if ok else 1), (args, result.stderr.decode('utf-16le', 'replace'))

    for suffix in ('_noeof', '_windows', '_binary_data', '_multi_lzss_blocks', '3_lowdist_reset',
                   '5_stored', '5_compressed', '5_multiple_files', '5_multiple_files_solid',
                   '5_solid', '5_stored_manyfiles', '5_fileattr', '5_arm', '5_win32'):
        arc = sample(suffix)
        expected, output = root/('ref'+suffix), root/('out'+suffix)
        subprocess.run([reference, 'x', '-bso0', '-y', '-o'+str(expected), arc], check=True, timeout=40)
        run('--test', arc)
        run('--extract', arc, output)
        actual = output / arc.stem if len(list(expected.iterdir())) > 1 else output
        assert tree(expected) == tree(actual) and tree(actual), suffix
        print(arc.stem, 'native PASS')

    begin = b'Rar!\x1a\x07\x01\0' + block(b'\x01\0\0')
    end = block(b'\x05\x04\0')
    arc = root/'资料.rar'
    # 两套 RAR5 长度表。只给 A、B 分配一位码，块尾保留三位字面量。
    for version, count in [(0, 430), (1, 446)]:
        bits = '00010001' + '0'*72 + '0'*65 + '11' + '0'*(count-67) + '010'
        tail = (len(bits)-1) % 8
        body = int(bits + '0'*(7-tail), 2).to_bytes((len(bits)+7)//8, 'big')
        flags = 0xc0 | tail
        stream = bytes([flags, 0x5a ^ flags ^ len(body), len(body)]) + body
        header = block(bytes([2, 2, len(stream), 4, 3, 32]) + struct.pack('<I', zlib.crc32(b'ABA')) +
                       vint(128 + version) + bytes([0, 1, 97]))
        arc.write_bytes(begin + header + stream + end)
        assert subprocess.check_output([reference, 'x', '-so', arc], timeout=30) == b'ABA'
        run('--extract', arc, root/str(version))
        assert (root/str(version)/'a').read_bytes() == b'ABA'
    print('RAR5 64/80 distance symbols PASS')
    first = stored('资料/说明.txt', '内容'.encode())
    last = stored('资料/空文件', b'')
    arc.write_bytes(begin + first + last + end)
    run('--extract', arc, root/'中文')
    assert (root/'中文/资料/说明.txt').read_text(encoding='utf8') == '内容'
    assert (root/'中文/资料/空文件').read_bytes() == b''

    for suffix in ('', '_compress_normal', '5_unicode'):
        run('--test', sample(suffix), ok=False)
    for broken in (begin + first + stored('../bad', b'x') + end,
                   begin + first + first + end,
                   begin + first + stored('later', b'second')[:-1] + b'!' + end,
                   begin + first[:-1], begin + first + end[:-1],
                   begin + first + bytes(10), sample('5_compressed').read_bytes()[:-15] + end):
        arc.write_bytes(broken)
        run('--extract', arc, root/'rejected', ok=False)
        assert not tree(root/'rejected') and not (root/'bad').exists()
    print('Unicode, empty files, links, CRC, truncation and cleanup PASS')
    run('--test', sample('_filter'), ok=False)
    run('--test', sample('_filter'), native=False)
    run('--extract', sample('_filter'), root/'compat', native=False)
    assert (root/'compat/bsdcat.exe').read_bytes() == subprocess.check_output(
        [reference, 'x', '-so', sample('_filter')], timeout=30)
    print('RAR VM compatibility fallback PASS')
