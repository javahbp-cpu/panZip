"""TAR/GZIP interoperability, headers, long paths, checksums and atomic output."""
from pathlib import Path
from tempfile import TemporaryDirectory
import gzip
import io
import os
import random
import subprocess
import tarfile
import zipfile
import zlib

base = Path(__file__).resolve().parents[1]
exe = base / os.environ.get('FENGZIP_TEST_BIN', 'panZip.exe')
seven = base/'build/7zip-26.06-norar/7z.exe'


def run(*args, ok=True, native=True):
    result = subprocess.run([exe, *args], capture_output=True, env=env if native else None, timeout=90)
    assert result.returncode == (0 if ok else 1), (args, result.returncode, result.stderr.decode('utf-16le', 'replace'))


def refuse(file, data, native=True):
    file.write_bytes(data)
    out = root/'failed'
    run('--extract', file, out, ok=False, native=native)
    assert not list(out.glob('*')), file
    assert not (root/'escaped.txt').exists()


def one(name, content=b'data', kind=tarfile.REGTYPE, link='', fmt=tarfile.PAX_FORMAT):
    data = io.BytesIO()
    with tarfile.open(fileobj=data, mode='w', format=fmt) as tar:
        header = tarfile.TarInfo(name)
        header.size = len(content)
        header.type = kind
        header.linkname = link
        tar.addfile(header, io.BytesIO(content))
    return data.getvalue()


with TemporaryDirectory(prefix='stream-tar-', dir=base/'build') as temp:
    root = Path(temp)
    blocked = root/'blocked'
    blocked.touch()
    env = dict(os.environ, TMP=str(blocked), TEMP=str(blocked))
    rng = random.Random(11)
    source = root/'样本'
    source.mkdir()
    (source/'空目录').mkdir()
    (source/'空文件').touch()
    long_name = '报告-' + 'abc'*36 + '-中文.txt'
    content = rng.randbytes(1051037) + b'abc'*420000
    item = source/long_name
    item.write_bytes(content)
    for ext in ('tar', 'tar.gz', 'tgz', 'tar.bz2', 'tar.xz'):
        native = ext in ('tar', 'tar.gz', 'tgz')
        path = root/('demo.'+ext)
        run('--pack', path, source, native=native)
        run('--test', path, native=native)
        with tarfile.open(path) as tar:
            assert tar.extractfile('样本/'+long_name).read() == content
            assert tar.getmember('样本/空目录').isdir()
            assert tar.extractfile('样本/空文件').read() == b''
        subprocess.run([seven, 't', path], check=True, capture_output=True)
        run('--extract', path, root/ext, native=native)
        assert (root/ext/source.name/long_name).read_bytes() == content
        assert (root/ext/source.name/'空目录').is_dir()
        if not native:
            refuse(root/('damaged.'+ext), path.read_bytes()[:-12], native=False)
    print('Native TAR, GZIP, PAX and streaming XZ/BZip2 round trips PASS')
    # A parent may first appear as a file or as an implicit directory.
    for ext, mode in [('tar', 'w'), ('tar.gz', 'w:gz'), ('tar.xz', 'w:xz'), ('tar.bz2', 'w:bz2')]:
        for reverse in (False, True):
            items = [('docs', b'F'), ('docs/docs/child', b'C')]
            if reverse:
                items.reverse()
            items += [('docs (2)/keep', b'K'), ('Docs/X', b'X'), ('Docs/x', b'x')]
            arc = root/('parents.'+ext)
            with tarfile.open(arc, mode) as tar:
                for name, data in items:
                    info = tarfile.TarInfo(name)
                    info.size = len(data)
                    tar.addfile(info, io.BytesIO(data))
            mark = b'[ZoneTransfer]\r\nZoneId=3\r\n'
            Path(str(arc)+':Zone.Identifier').write_bytes(mark)
            out = root/('parents-'+ext+str(reverse))
            run('--extract', arc, out, native=ext in ('tar', 'tar.gz'))
            actual = {p.relative_to(out/'parents').as_posix(): p.read_bytes() for p in out.rglob('*') if p.is_file()}
            assert actual == {('docs (3)' if reverse else 'docs'): b'F',
                              ('docs' if reverse else 'docs (3)')+'/docs/child': b'C',
                              'docs (2)/keep': b'K', 'Docs (4)/X': b'X', 'Docs (4)/x (2)': b'x'}, actual
            assert all(Path(str(out/'parents'/name)+':Zone.Identifier').read_bytes() == mark for name in actual)
    print('TAR variants, both orders, implicit parents, case, reserved names and origin PASS')
    for fmt in [tarfile.GNU_FORMAT, tarfile.PAX_FORMAT, tarfile.USTAR_FORMAT]:
        name = 'abc/'+'def/'*(25 if fmt == tarfile.USTAR_FORMAT else 0)+('test.txt' if fmt == tarfile.USTAR_FORMAT else long_name)
        data = one('./'+name, content, fmt=fmt)
        sample = root/'standard.tgz'
        sample.write_bytes(gzip.compress(data[:1500])+gzip.compress(data[1500:]))
        run('--test', sample)
        run('--extract', sample, root/str(fmt))
        assert (root/str(fmt)/name).read_bytes() == content
    print('GNU longname, USTAR prefix, PAX and concatenated GZIP PASS')
    path = root/'single.gz'
    run('--pack', path, item)
    assert gzip.decompress(path.read_bytes()) == content
    run('--extract', path, root/'gz-out')
    assert (root/'gz-out'/long_name).read_bytes() == content
    header = b'\x1f\x8b\x08\x1e' + bytes(6) + b'\x04\0abcd' + b'file.txt\0comment\0'
    header += (zlib.crc32(header) & 65535).to_bytes(2, 'little')
    packed = header + gzip.compress(b'first')[10:] + gzip.compress(b'last') + bytes(8)
    path.write_bytes(packed)
    run('--extract', path, root/'concat')
    assert (root/'concat/file.txt').read_bytes() == b'firstlast'
    path = root/'empty.gz'
    run('--pack', path, source/'空文件')
    assert gzip.decompress(path.read_bytes()) == b''
    print('GZIP FNAME, FHCRC, extra fields, comments, empty input and multiple members PASS')
    broken = root/'bad.gz'
    for pos in [len(header)-1, -16, -12]:
        bad = bytearray(packed)
        bad[pos] ^= 1
        refuse(broken, bad)
    refuse(broken, packed[:-11])
    refuse(broken, packed+b'garbage')
    for bad in ['../escaped.txt', '/absolute', 'a/../b', 'a:stream', 'CON.txt', 'a./b']:
        refuse(root/'bad.tar', one(bad))
    for kind in [tarfile.SYMTYPE, tarfile.LNKTYPE, tarfile.CHRTYPE]:
        refuse(root/'bad.tar', one('link', b'', kind, '../escaped.txt'))
    good = one('file.txt')
    refuse(root/'bad.tar', good[:700])
    refuse(root/'bad.tar', good[:1536])
    refuse(root/'bad.tar', b'x'+good[1:])
    refuse(root/'bad.tar', good+one('extra.txt'))
    refuse(root/'bad.tar', good[:1024]+good)
    refuse(root/'bad.tar.gz', gzip.compress(good)[:-3])
    print('TAR/GZIP unsafe paths, links, duplicate entries, truncation and bad CRC rejected PASS')
    old = root/'old.zip'
    with zipfile.ZipFile(old, 'w') as z:
        z.writestr('file.txt', b'data')
    new = root/'no-crc.tar'
    new.write_bytes(good)
    result = subprocess.run([exe, '--compare', old, new], env=env, capture_output=True, check=True)
    assert b'unknown=1\n' in result.stdout
    run('--delta', old, new, root/'no-change')
    assert not (root/'no-change').exists()
