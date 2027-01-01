"""Verify native 7Z paths without allowing the Windows fallback engine to start."""
import os
import random
import struct
import zlib
import zipfile
import subprocess
import tempfile
from pathlib import Path

base = Path(__file__).resolve().parents[1]
app = base / os.environ.get('FENGZIP_TEST_BIN', 'panZip.exe')
encoder = base / 'build/7zip-26.06-norar/7z.exe'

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
    # 用包内改名构造 Windows 文件系统无法直接创建的路径。
    files = [('docs', b'F'), ('docs/docs/child', b'C'), ('docs (2)/keep', b'K'),
             ('More/a', b'A'), ('more/b', b'B'), ('More/A', b'other')]
    pairs = []
    for i, (name, data) in enumerate(files):
        temp = 'member-%d' % i
        (root/temp).write_bytes(data)
        pairs += [temp, name]
    for mode in ('on', 'off'):
        arc = root/('parents-'+mode+'.7z')
        subprocess.run([encoder, 'a', '-bso0', '-ms='+mode, arc, 'member-*'], cwd=root, check=True, timeout=30)
        subprocess.run([encoder, 'rn', '-bso0', '-ssc', arc, *pairs], cwd=root, check=True, timeout=30)
        mark = b'[ZoneTransfer]\r\nZoneId=3\r\n'
        Path(str(arc)+':Zone.Identifier').write_bytes(mark)
        out = root/('out-'+mode)
        check(['--test', arc])
        check(['--extract', arc, out])
        actual = {p.relative_to(out/arc.stem).as_posix(): p.read_bytes() for p in out.rglob('*') if p.is_file()}
        assert actual == {'docs': b'F', 'docs (3)/docs/child': b'C', 'docs (2)/keep': b'K',
                          'More/a': b'A', 'more (2)/b': b'B', 'More/A (2)': b'other'}, actual
        assert all(Path(str(out/arc.stem/name)+':Zone.Identifier').read_bytes() == mark for name in actual)
    print('7Z solid and independent groups, implicit parents, numbering, case and origin PASS')
    # 跨越多个写入缓冲区和字典回卷边界，混合原始块、重叠引用和多个子流。
    large = root/'large'
    large.mkdir()
    rng = random.Random(73)
    for i in range(6):
        (large/f'{i}.bin').write_bytes(rng.randbytes(157001) + bytes([i])*242111
                                      + (b'abcd123'*80001) + rng.randbytes(93007))
    for idx, mode in enumerate(('-m0=LZMA2:d=64k', '-m0=LZMA:d=1m', '-mx0')):
        arc = root/('large'+str(idx)+'.7z')
        target = root/('out'+str(idx))
        subprocess.run([encoder, 'a', '-bso0', '-ms=on', mode, arc, 'large'],
                       cwd=root, check=True, timeout=90)
        check(['--extract', arc, target])
        assert tree(target/'large') == tree(large)
        if mode == '-mx0':
            damaged = bytearray(arc.read_bytes())
            damaged[4500000] ^= 1
            arc.write_bytes(damaged)
            check(['--extract', arc, root/'crc-out'], ok=False)
            assert not tree(root/'crc-out')
    print('large solid blocks, dictionary wrap and late CRC failure PASS')
    # 让 Windows 并行调度独立的固实组。关闭头压缩以便只损坏压缩数据。
    (large/'空白').touch()
    (large/'子目录').mkdir()
    (large/'子目录'/'中文.txt').write_bytes('并行解压'.encode()*14000)
    for idx, (method, solid) in enumerate((('LZMA2', 'off'), ('LZMA2', '2f'), ('LZMA', '2f'))):
        arc, target = root/f'groups{idx}.7z', root/f'group-out{idx}'
        subprocess.run([encoder, 'a', '-bso0', '-mhc=off', '-mf=off', f'-ms={solid}',
                        f'-m0={method}:d=64k', arc, large.name], cwd=root, check=True, timeout=90)
        check(['--test', arc])
        check(['--extract', arc, target])
        assert tree(target/large.name) == tree(large)
        damaged = bytearray(arc.read_bytes())
        end = 32 + struct.unpack_from('<Q', damaged, 12)[0]
        damaged[end-3000] ^= 0x80
        arc.write_bytes(damaged)
        check(['--test', arc], ok=False)
        check(['--extract', arc, root/'groups-bad'], ok=False)
        assert not tree(root/'groups-bad')
    print('Independent LZMA/LZMA2 groups, empty items, Unicode, corruption and cleanup PASS')
    # 一个固实组内每 4 MiB 重置一次字典。让文件边界恰好重合，并检查最后一段的错误。
    aligned = root/'aligned'
    aligned.mkdir()
    for i in range(16):
        (aligned/f'{i:02}.bin').write_bytes(bytes([i]) * (4 << 20))
    arc = root/'resets.7z'
    subprocess.run([encoder, 'a', '-bso0', '-mhc=off', '-mf=off', '-ms=on', '-mmt=4',
                    '-m0=LZMA2:d=1m:c=4m', arc, aligned.name], cwd=root, check=True, timeout=90)
    check(['--test', arc])
    check(['--extract', arc, root/'reset-out'])
    for p in aligned.iterdir():
        assert (root/'reset-out'/aligned.name/p.name).read_bytes() == p.read_bytes()
    data = bytearray(arc.read_bytes())
    end = 32 + struct.unpack_from('<Q', data, 12)[0]
    assert data[end-1] == 0
    data[end-1] = 1
    arc.write_bytes(data)
    check(['--test', arc], ok=False)
    check(['--extract', arc, root/'reset-bad'], ok=False)
    assert not tree(root/'reset-bad')
    print('LZMA2 solid archive with aligned dictionary resets and invalid final control byte PASS')
    # 没有可用的释放目录，普通 ZIP 仍能列目录、提取并校验。
    simple = root/'simple.zip'
    with zipfile.ZipFile(simple, 'w') as f:
        f.writestr('归档/', b'')
        f.writestr('归档/data.txt', b'abcd'*90000, zipfile.ZIP_DEFLATED)
        f.writestr('归档/raw.bin', b'stored')
    check(['--extract', simple, root/'zip-out'])
    assert tree(root/'zip-out'/'归档') == {Path('data.txt'): b'abcd'*90000, Path('raw.bin'): b'stored'}
    with zipfile.ZipFile(simple, 'w') as f:
        item = zipfile.ZipInfo('link')
        item.create_system = 3
        item.external_attr = 0o120777 << 16
        f.writestr(item, 'target')
    check(['--extract', simple, root/'links'], ok=False)
    assert not (root/'links').exists()
    print('native ZIP directory, stored, deflate and symlink rejection PASS')
    # 同包混合 GBK、未标记 UTF-8、标准 UTF-8 和 Info-ZIP Unicode Path。
    mixed = root/'旧版中文.zip'
    def unicode_path(raw, text, damage=False):
        name = text.encode()
        return struct.pack('<HHBI', 0x7075, len(name)+5, 1, zlib.crc32(raw) ^ damage) + name

    raw_names = ['目录/报价单.txt'.encode('gbk'), '资料/春天.txt'.encode()]
    aliases = [bytes([65+i])*len(name) for i, name in enumerate(raw_names)]
    with zipfile.ZipFile(mixed, 'w') as f:
        for i, alias in enumerate(aliases):
            f.writestr(alias.decode(), bytes([i]), zipfile.ZIP_DEFLATED)
        f.writestr('合同/文件.txt', b'utf8')
        for key, damage in [('legacy.txt', False), ('original.txt', True)]:
            item = zipfile.ZipInfo(key)
            item.extra = unicode_path(key.encode(), '收据.txt', damage)
            f.writestr(item, key.encode())
    blob = mixed.read_bytes()
    for raw, alias in zip(raw_names, aliases):
        assert blob.count(alias) == 2
        blob = blob.replace(alias, raw)
    mixed.write_bytes(blob)
    for mode in ('--extract', '--resume'):
        out = root/('中文'+mode)
        check([mode, mixed, out])
        for rel, data in [('目录/报价单.txt', b'\0'), ('资料/春天.txt', b'\1'),
                          ('合同/文件.txt', b'utf8'), ('收据.txt', b'legacy.txt'), ('original.txt', b'original.txt')]:
            assert (out/mixed.stem/rel).read_bytes() == data
    with zipfile.ZipFile(mixed, 'w') as f:
        item = zipfile.ZipInfo('safe.txt')
        item.extra = unicode_path(b'safe.txt', '../越界.txt')
        f.writestr(item, b'bad')
    check(['--extract', mixed, root/'unsafe-unicode'], ok=False)
    assert not (root/'越界.txt').exists()
    print('native mixed GBK/UTF-8, Unicode Path CRC, resume and unsafe path rejection PASS')
    # 构造带 ZIP64 偏移量和 NTFS 时间的单卷包，无需写入数 GiB 的测试数据。
    wide = root/'wide.zip'
    with zipfile.ZipFile(wide, 'w') as f:
        item = zipfile.ZipInfo('sample.txt')
        item.extra = struct.pack('<HHIHHQQQ',10,32,0,1,24,133500000000000000,0,0)
        f.writestr(item, b'zip64')
    raw = wide.read_bytes()
    end = bytearray(raw[-22:])
    start = struct.unpack_from('<I', end, 16)[0]
    header = bytearray(raw[start:-22])
    name_size, extra_size = struct.unpack_from('<HH', header, 28)
    struct.pack_into('<I', header, 42, 0xffffffff)
    struct.pack_into('<H', header, 30, extra_size + 12)
    header[46+name_size:46+name_size] = struct.pack('<HHQ', 1, 8, 0)
    struct.pack_into('<II', end, 12, len(header), 0xffffffff)
    record = struct.pack('<IQHHIIQQQQ', 0x06064b50,44,45,45,0,0,1,1,len(header),start)
    locator = struct.pack('<IIQI', 0x07064b50,0,start+len(header),1)
    wide.write_bytes(raw[:start]+header+record+locator+end)
    check(['--extract',wide,root/'wide-out'])
    assert (root/'wide-out'/'sample.txt').read_bytes() == b'zip64'
    for at in (start+46+name_size+4, len(raw[:start]+header)+48, wide.stat().st_size-34):
        damaged = bytearray(raw[:start]+header+record+locator+end)
        struct.pack_into('<Q', damaged, at, 0xffffffffffffffff)
        wide.write_bytes(damaged)
        check(['--extract',wide,root/'wide-bad'],ok=False)
        assert not tree(root/'wide-bad')
    print('ZIP64 central offsets, NTFS and invalid positions PASS')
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
