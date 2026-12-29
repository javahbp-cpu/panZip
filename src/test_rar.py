"""Verify native RAR extraction against independently decoded test fixtures."""
import hashlib
import json
import os
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path

base = Path(__file__).resolve().parents[1]
app = base / os.environ.get('FENGZIP_TEST_BIN', 'panZip.exe')
# 由官方 7-Zip 26.06 独立解出的目录和内容，固定基准后不再依赖其 RAR 模块。
# 值为是否需要外层目录、按相对路径排序的文件树 JSON 的 SHA-256。
expected = {
    '_noeof': (False, '6641f65b7996b249027f37851cefcc33ac29998b267a0eb24b2afd10827bdbe1'),
    '_windows': (True, '657eeb263aa29ad1178c59a9114694db612ad6de72e4eb2d23b33aadd9563748'),
    '_binary_data': (True, '507c4926d2757180465aa85de522dbabdd09cb9e65922be1242f26d757360642'),
    '_multi_lzss_blocks': (False, '58bee8c90a7c263a9224abd67f2256dc8a24dcd2b271bbd1859843242b78720b'),
    '3_lowdist_reset': (False, '24614f1ba35d5b08a43e7f1e9bfa1211bb69ed41bb47fbb7c20abd3357728ee4'),
    '5_stored': (False, 'db65c92d9da7652d43e2c3e2b12896f6654412062a2d525fd8d0f3fff549ff95'),
    '5_compressed': (False, 'c0e482a545c96415ab6b7a70787fd8ec1b82970c4407601522e6089e39768e90'),
    '5_multiple_files': (True, '182ef7abcbbdf2b3f7ac0a3ec2f361e2ec2d756b08a43e323c97c99e87fd2c58'),
    '5_multiple_files_solid': (True, '182ef7abcbbdf2b3f7ac0a3ec2f361e2ec2d756b08a43e323c97c99e87fd2c58'),
    '5_solid': (True, '28307e07d650b1d4d98d6affe5959fcdb85f8e6cfaa2f38c38ebcf4d4c575293'),
    '5_stored_manyfiles': (True, 'd3ec447c06c171ff57948ba08d3a161e89e4a321e2b0eefbaa0a7b0b02d150ae'),
    '5_fileattr': (True, '93b0ca9ef6d9df3ba5a6aee701b453544b522fd5c28c9be567e8a760e498fd6c'),
    '5_arm': (False, 'd3840d0349db5de6dcb8308a80f6ef37a8c1f3b1f8f3408b3a3ef99bfaabd4b1'),
    '5_win32': (True, '47c88bba4b967b45863b86f17742196474e1998e71f76615278229d16362d732'),
}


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


def legacy(kind, flags, payload):
    header = struct.pack('<BHH', kind, flags, 7+len(payload)) + payload
    return struct.pack('<H', zlib.crc32(header) & 65535) + header


def bits_to_bytes(bits):
    return int(bits + '0' * (-len(bits) % 8), 2).to_bytes((len(bits)+7)//8, 'big')


def vm_archive(chain, expected, prefix=0):
    # 生成一个完整的 RAR3 流。每个过滤器用 MOV 写回结果长度，再返回。
    lengths = ['0'] * (299 + 60 + 17 + 28)
    for i in (65, 66, 256, 257):
        lengths[i] = '11'
    for i in (299, 300, 359, 360, 376, 377):
        lengths[i] = '10'
    bits = '00' + '000100100010' + '0'*68 + ''.join(lengths) + '01'*prefix
    for before, after in chain:
        program = bits_to_bytes('0' + '00000' + '0110011' + '0100011100' + '00' +
                                f'{after:06b}' + '101110')
        check = 0
        for x in program:
            check ^= x
        code = bytes([check]) + program
        record = bits_to_bytes('0'*12 + f'{before:06b}{len(code):06b}' +
                               ''.join(f'{x:08b}' for x in code))
        bits += '11' + f'{0xa6:08b}{len(record)-7:08b}' + ''.join(f'{x:08b}' for x in record)
    payload = bits_to_bytes(bits + '0000011001')  # AAB，再结束文件并丢弃码表
    fields = struct.pack('<IIBIIBBHI', len(payload), len(expected), 2, zlib.crc32(expected),
                         0, 29, 51, 1, 32)
    return (b'Rar!\x1a\x07\0' + legacy(0x73, 0, bytes(6)) +
            legacy(0x74, 0x8000, fields+b'a') + payload + legacy(0x7b, 0, b''))


def stored(name, data):
    encoded = name.encode()
    return block(bytes([2, 2]) + vint(len(data)) + b'\x04' + vint(len(data)) +
                 b'\x20' + struct.pack('<I', zlib.crc32(data)) + b'\0\0' +
                 vint(len(encoded)) + encoded) + data


def blake2sp(data):
    def node(level, index, last):
        return hashlib.blake2s(fanout=8, depth=2, node_depth=level, node_offset=index,
                               inner_size=32, last_node=last)

    root = node(1, 0, True)
    for lane in range(8):
        leaf = node(0, lane, lane == 7)
        for i in range(lane * 64, len(data), 512):
            leaf.update(data[i:i + 64])
        root.update(leaf.digest())
    return root.digest()


def hashed(data, crc=False, bad_hash=False, bad_crc=False):
    digest = bytearray(blake2sp(data))
    digest[0] ^= bad_hash
    extra = b'\x22\x02\0' + digest
    check = struct.pack('<I', zlib.crc32(data) ^ bad_crc) if crc else b''
    return block(bytes([2, 3, len(extra)]) + vint(len(data)) + bytes([4 if crc else 0]) +
                 vint(len(data)) + b'\x20' + check + b'\0\0\x01a' + extra) + data


def long_distance(power, distance_bits=27, name=b'a', bad_crc=False):
    # 先写 A 和 2**distance_bits 个 B，再从开头复制 5 字节。截断字典会丢掉 A。
    count = 1 << distance_bits
    table = ['0'] * 446
    for symbol in (65, 66, 262, 305):
        table[symbol] = '11'
    for symbol in (306, 306 + distance_bits * 2, 386, 387, 402, 403):
        table[symbol] = '10'
    repeats, literals = divmod(count - 1, 4097)
    bits = ('000100100010' + '0'*68 + ''.join(table) + '00' + '01'*(1 + literals) +
            ('1'*11 + '0')*repeats + '101' + '0'*(distance_bits - 4))
    tail = (len(bits)-1) % 8
    payload = int(bits + '0'*(7-tail), 2).to_bytes((len(bits)+7)//8, 'big')
    length = len(payload).to_bytes(2, 'little')
    flags = 0xc8 | tail
    stream = bytes([flags, 0x5a ^ flags ^ length[0] ^ length[1]]) + length + payload
    check = zlib.crc32(b'A')
    chunk = b'B' * min(count, 1 << 20)
    for _ in range(count // len(chunk)):
        check = zlib.crc32(chunk, check)
    check = zlib.crc32(b'ABBBB', check)
    return block(b'\x02\x02' + vint(len(stream)) + b'\x04' + vint(count + 6) + b'\x20' +
                 struct.pack('<I', check ^ bad_crc) + vint(129 + (power << 10)) +
                 b'\0' + vint(len(name)) + name) + stream


with tempfile.TemporaryDirectory(dir=base/'build') as work:
    root = Path(work)
    # 即使临时目录不可用，RAR 也能在主进程内解码。
    blocked = root/'blocked'
    blocked.touch()
    env = dict(os.environ, TMP=str(blocked), TEMP=str(blocked),
               PATH=str(Path(os.environ['SystemRoot'])/'System32'))

    def run(*args, ok=True, native=True):
        result = subprocess.run([app, *args], capture_output=True, timeout=40,
                                env=env if native else None)
        assert result.returncode == (0 if ok else 1), (args, result.stderr.decode('utf-16le', 'replace'))

    for suffix, (wrapped, digest) in expected.items():
        arc = sample(suffix)
        output = root/('out'+suffix)
        run('--test', arc)
        run('--extract', arc, output)
        actual = tree(output / arc.stem if wrapped else output)
        manifest = json.dumps(actual, sort_keys=True, separators=(',', ':')).encode()
        assert actual and hashlib.sha256(manifest).hexdigest() == digest, suffix
        print(arc.stem, 'native PASS')

    begin = b'Rar!\x1a\x07\x01\0' + block(b'\x01\0\0')
    end = block(b'\x05\x04\0')
    arc = root/'资料.rar'
    paths = root/'parents.rar'
    items = [('docs/child', b'child'), ('docs', b'file'), ('docs (2)/keep', b''),
             ('More/a', b'1'*(3 << 20)), ('more/b', b'2'*(3 << 20)), ('More/A', b'other')]
    paths.write_bytes(begin + b''.join(stored(n, v) for n, v in items) + end)
    mark = b'[ZoneTransfer]\r\nZoneId=3\r\n'
    Path(str(paths)+':Zone.Identifier').write_bytes(mark)
    out = root/'parents-out'
    run('--test', paths)
    run('--extract', paths, out)
    target = out/paths.stem
    names = ['docs/child', 'docs (3)', 'docs (2)/keep', 'More/a', 'more (2)/b', 'More/A (2)']
    assert {p.relative_to(target).as_posix() for p in out.rglob('*') if p.is_file()} == set(names)
    for name, (_, data) in zip(names, items):
        assert (target/name).read_bytes() == data, name
        assert Path(str(target/name)+':Zone.Identifier').read_bytes() == mark
    paths.write_bytes(begin + stored('same', b'1') + stored('same', b'2') + end)
    run('--extract', paths, root/'duplicate', ok=False)
    assert not list((root/'duplicate').glob('*'))
    print('RAR5 parallel groups, implicit parents, reserved names, duplicate rejection and origin PASS')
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
        mark = b'[ZoneTransfer]\r\nZoneId=3\r\n'
        Path(str(arc) + ':Zone.Identifier').write_bytes(mark)
        run('--extract', arc, root/str(version))
        assert (root/str(version)/'a').read_bytes() == b'ABA'
        assert Path(str(root/str(version)/'a') + ':Zone.Identifier').read_bytes() == mark
    print('RAR5 64/80 distance symbols PASS')
    for count in (0, 1, 63, 64, 65, 511, 512, 513, 65537):
        data = bytes(i % 251 for i in range(count))
        arc.write_bytes(begin + hashed(data, crc=count % 2 == 0) + end)
        run('--test', arc)
    for bad in (hashed(data, True, bad_crc=True), hashed(data, True, bad_hash=True),
                hashed(data, bad_hash=True)):
        arc.write_bytes(begin + bad + end)
        run('--extract', arc, root/'bad-check', ok=False)
        assert not tree(root/'bad-check')
    print('BLAKE2sp boundary cases, CRC + BLAKE2sp and rollback PASS')
    for power, distance_bits, ok in ((11, 27, True), (19, 19, True), (20, 19, False),
                                     (0, 19, False)):
        arc.write_bytes(begin + long_distance(power, distance_bits) + end)
        run('--test', arc, ok=ok)
    print('128 MiB + 1 back-reference, 64 GiB declaration and invalid windows PASS')
    # 独立文件并行时，混合的 Store 和空文件也要写入并校验。任一组失败都应撤销整次解压。
    entries = [long_distance(5, 21, name) for name in (b'a', b'b', b'c')]
    prefix = begin + entries[0] + stored('note', b'hello') + entries[1] + stored('empty', b'')
    arc.write_bytes(prefix + entries[2] + end)
    run('--extract', arc, root/'groups')
    digest = hashlib.sha256(b'A' + (1 << 21)*b'B' + b'ABBBB').hexdigest()
    assert tree(root/'groups'/arc.stem) == {
        'a': digest, 'b': digest, 'c': digest, 'note': hashlib.sha256(b'hello').hexdigest(),
        'empty': hashlib.sha256(b'').hexdigest()}
    for corrupt in (prefix + long_distance(5, 21, b'c', True),
                    begin + entries[1] + entries[2] + hashed(b'', bad_hash=True)):
        arc.write_bytes(corrupt + end)
        run('--extract', arc, root/'bad-groups', ok=False)
        assert not tree(root/'bad-groups')
    print('Independent RAR5 entries, mixed stored files and CRC rollback PASS')
    first = stored('资料/说明.txt', '内容'.encode())
    last = stored('资料/空文件', b'')
    arc.write_bytes(begin + first + last + end)
    run('--extract', arc, root/'中文')
    assert (root/'中文/资料/说明.txt').read_text(encoding='utf8') == '内容'
    assert (root/'中文/资料/空文件').read_bytes() == b''

    for i, (chain, output, prefix) in enumerate([
        ([(2, 1)], b'AB', 0), ([(2, 3)], b'AA\0B', 0), ([(2, 0)], b'B', 0),
        ([(2, 1), (1, 2)], b'A\0B', 0), ([(2, 1)], b'AB', 65535),
    ]):
        dest = root/f'vm-{i}'
        expected_data = b'B'*prefix + output
        arc.write_bytes(vm_archive(chain, expected_data, prefix))
        run('--extract', arc, dest)
        assert (dest/'a').read_bytes() == expected_data
    for chain in ([(2, 3)], [(2, 1), (2, 1)]):
        arc.write_bytes(vm_archive(chain, b'AB'))
        run('--extract', arc, root/'vm-failure', ok=False)
        assert not tree(root/'vm-failure')
    print('RAR VM length changes, chained filters, block boundary and cleanup PASS')

    # 旧版文件头未标 Unicode 时，直接解码 GBK 文件名，校验路径后再写盘。
    name = '文档.txt'.encode('gbk')
    fields = struct.pack('<IIBIIBBHI', 1, 1, 2, zlib.crc32(b'A'), 0, 29, 48, len(name), 32)
    arc.write_bytes(b'Rar!\x1a\x07\0' + legacy(0x73, 0, bytes(6)) +
                    legacy(0x74, 0x8000, fields+name) + b'A' + legacy(0x7b, 0, b''))
    run('--extract', arc, root/'legacy')
    assert (root/'legacy/文档.txt').read_bytes() == b'A'
    # 旧版属性、注释、签名和恢复记录不应被解压成文件。
    meta = legacy(0x77, 0x8000, struct.pack('<I', 3) + bytes(11)) + b'xyz'
    meta += legacy(0x76, 0, bytes(8)) + legacy(0x79, 0, bytes(8))
    arc.write_bytes(arc.read_bytes()[:-7] + meta + legacy(0x7b, 0, b''))
    run('--test', arc)
    corrupt = bytearray(arc.read_bytes())
    corrupt[corrupt.index(meta) + 14] ^= 1
    arc.write_bytes(corrupt)
    run('--extract', arc, root/'bad-metadata', ok=False)
    assert not tree(root/'bad-metadata')
    print('Legacy GBK name, metadata and header CRC PASS')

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
    run('--test', sample('_ppmd_lzss_conversion'))
    run('--extract', sample('_filter'), root/'filters')
    assert tree(root/'filters') == {'bsdcat.exe': 'a961532b3a196e0b2c0126ad6f35d511c9fdfeadacbe78a1b15dc221251ad9a2'}
    run('--test', sample('').parent/'rar202-comment-nopsw.rar')
    print('PPMd/LZ transition, E8E9/Delta and legacy comments PASS')

    fixtures = sample('').parent
    for name in ('BIGLZ.RAR', 'SOLID.RAR', 'unpack20_keep_tables.rar', 'unpack20_multiblock.rar',
                 'unpack20_audio_text.rar', 'doc_154_best.rar', 'readme_154_normal.rar'):
        run('--test', fixtures/('early-' + name))
    for name, tail, length in [('CMULTIV', 6, 98304), ('MULTIVOL', 2, 65536)]:
        parts = [root/(name + ext) for ext in ['.rar'] + [f'.r{i:02}' for i in range(tail+1)]]
        for part in parts:
            part.write_bytes((fixtures/('early-' + part.name.upper())).read_bytes())
        run('--extract', parts[-1], root/name)
        assert [p.stat().st_size for p in (root/name).rglob('*') if p.is_file()] == [length]
        data = parts[1].read_bytes()
        parts[1].unlink()
        run('--test', parts[0], ok=False)
        parts[1].write_bytes(data[:-1] + bytes([data[-1] ^ 1]))
        run('--extract', parts[0], root/'bad-part', ok=False)
        assert not tree(root/'bad-part')
    print('Early RAR stored and compressed volumes, missing and damaged parts PASS')
    for name in (
        'Rar15.rar', 'Rar2.rar', 'Rar15.large_entry.rar', 'Rar20.large_entry.rar',
        'Rar2.file_comment.rar', 'Rar2.main_header_comment.rar', 'Rar4.mixed.ppm_solid.rar',
        'Rar5.crc_blake2.rar', 'Rar.Audio_program.rar', 'rar14-solid.rar', 'rar14-empty.rar',
        'BoatModernEnglish-audio-text-unpack20.rar',
        'BoatModernEnglish-audio-text-unpack30.rar',
        'BoatModernEnglish-regular-unpack15-dos.rar',
        'BoatModernEnglish-regular-unpack15-win.rar',
        'BoatModernEnglish-regular-unpack20.rar', 'delta_64_channels.rar',
        'generic_delta_padding_mutation.rar', 'generic_static_data_call_ret.rar',
        'ppmd_embedded_vm_filter.rar', 'solid_e8_filter_member_offset.rar',
        'x86_e8e9_64k_blocks_rar602.rar', 'ppmd_escape_rar300.rar', 'ppmd_lorem_rar300.rar',
        'ppmd_lz_match_rar300.rar', 'ppmd_mixed_rar300.rar', 'ppmd_solid_rar300.rar',
        'ppmd_solid_restarts_rar393.rar', 'rar5-blake.rar',
    ):
        run('--test', fixtures/name)
    run('--extract', fixtures/'rar5-blake.rar', root/'hash')
    expected_text = b''.join(f'{i:03}\n'.encode() for i in range(512))
    assert sorted(p.read_bytes() for p in (root/'hash').rglob('*.txt')) == [expected_text]*2
    run('--extract', fixtures/'audio-filter-noncanonical.rar', root/'invalid-vm', ok=False)
    assert not tree(root/'invalid-vm')
    print('RAR 1.x/2.x, audio, PPMd restarts, VM filters and BLAKE2sp fixtures PASS')
    for tail in ['rar3-old.r01', 'rar3-vols.part2.rar', 'rar5-vols.part3.rar']:
        dest = root/tail.replace('.', '-')
        run('--extract', fixtures/tail, dest)
        files = sorted(p for p in dest.rglob('*') if p.is_file())
        assert [p.name for p in files] == ['bigfile.txt', 'smallfile.txt']
        assert hashlib.sha256(b''.join(p.read_bytes() for p in files)).hexdigest() == (
            '794be395a772eaf0bba710276d74043e725992519e0a8a7ccf22d83a697c2c3f')
    for version in (3, 5):
        volumes = [root/f'v{version}.part{i:02}.rar' for i in (1, 2, 3)]
        chunks = [(fixtures/f'rar{version}-vols.part{i}.rar').read_bytes() for i in (1, 2, 3)]
        volumes[0].write_bytes(chunks[0])
        run('--test', volumes[0], ok=False)
        volumes[2].write_bytes(chunks[2])
        run('--test', volumes[2], ok=False)
        volumes[1].write_bytes(chunks[1])
        run('--test', volumes[2])
        volumes[1].write_bytes(chunks[0])
        run('--test', volumes[0], ok=False)
        damaged = bytearray(chunks[1])
        damaged[1000] ^= 1
        volumes[1].write_bytes(damaged)
        run('--extract', volumes[2], root/'damaged', ok=False)
        assert not tree(root/'damaged')
    print('RAR3/5 volumes, old numbering, missing, swapped and corrupt parts PASS')

    arc.write_bytes(begin[:8] + block(b'\x01\0\x01') + first + block(b'\x05\x04\x01'))
    part = root/'split.part1.rar'
    part.write_bytes(begin + first + end)
    for unsupported in (sample('5_encrypted'), sample('4_encrypted_filenames'), arc, part):
        for native in (True, False):
            run('--test', unsupported, ok=False, native=native)
            run('--extract', unsupported, root/'unsupported', ok=False, native=native)
            assert not tree(root/'unsupported')
    print('Missing password and malformed volumes rejected without fallback PASS')

    # 同一份 RAR5，panZip 原生可读，内置的通用组件不能解码。
    engine = base/'build/7zip-26.06-norar/7z.exe'
    result = subprocess.run([engine, 't', sample('5_compressed')], capture_output=True, timeout=30)
    assert result.returncode == 2, result
    run('--test', sample('5_compressed'), native=False)
    print('No RAR decoder in the 7-Zip component PASS')
