"""Compare the shipped binaries' imports against the Windows 7 export list."""
import ctypes as c
import hashlib
import json
import struct
import zlib
import os
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory
import urllib.request

base = Path(__file__).resolve().parents[1]
build = base / 'build'
tool = build / 'llvm-mingw-20261215-msvcrt-x86_64/bin/llvm-readobj.exe'
ref = '6214e558dcbd9f21c78b51e45787d290701aa4b8'
def read_exports(arch, digest):
    url = f'https://raw.githubusercontent.com/Chuyu-Team/YY-Thunks/{ref}/src/YY.Depends.Analyzer/Config/{arch}/6.1.7600.txt'
    cache = build / f'win7-{arch}-exports.txt'
    if not cache.exists():
        with urllib.request.urlopen(url, timeout=60) as response:
            body = response.read()
    else:
        body = cache.read_bytes()
    if hashlib.sha256(body).hexdigest() != digest:
        raise ValueError('Win7 export list checksum mismatch')
    if not cache.exists():
        cache.write_bytes(body)

    exports = {}
    for line in body.decode('utf-8-sig', errors='replace').splitlines():
        if line.startswith('['):
            table = exports.setdefault(line.strip('[]').lower(), set())
        elif '=' in line:
            ordinal, name = line.split('=', 1)
            table.update((name, '#' + ordinal))
    return exports

tables = {
    'x86_64': read_exports('x64','f0d766c8451e1199328f902bf96bc94250bc6b042ae5556b5ddbce6685cc1fd5'),
    'i386': read_exports('x86','0054716b398abeeeaf3a438a96c452d5a345f2f0fb96cac2af495cf753788c9a'),
}

def check(path):
    text = subprocess.check_output([tool, '--coff-imports', '--file-headers', path], text=True)
    # 官方 7z.sfx 为 32 位，其余为 64 位。
    arch = 'i386' if path.name == '7z.sfx' else 'x86_64'
    assert f'Arch: {arch}' in text
    exports = tables[arch]
    for field in ('OperatingSystemVersion', 'SubsystemVersion'):
        version = tuple(int(re.search(part + field + r': (\d+)', text)[1]) for part in ('Major', 'Minor'))
        assert version <= (6, 1), (path, field, version)
    assert 'DelayImportDescriptorRVA: 0x0' in text
    missing = []
    count = 0
    for block in re.findall(r'^Import \{(.*?)^\}', text, re.M | re.S):
        dll = re.search(r'Name: (\S+)', block)[1].lower()
        symbols = re.findall(r'Symbol: (.*?) \((\d+)\)', block)
        assert symbols and len(symbols) == block.count('Symbol: '), block
        for name, ordinal in symbols:
            symbol = name or '#' + ordinal
            count += 1
            if symbol not in exports.get(dll, ()):
                missing.append(dll + '!' + symbol)
    assert count, path
    print(path.name, count, 'imports, missing:', ', '.join(missing) or 'none')
    return missing

app = base / os.environ.get('FENGZIP_TEST_BIN', 'panZip.exe')
payloads = [build/'panZipShell.dll'] + [build/'7zip-26.06-norar'/f for f in ('7z.exe','7zG.exe','7z.dll','7z.sfx')]
binary = app.read_bytes()
# 以数据文件方式读取资源，并用与运行时不同的解码器独立校验每个组件。
k = c.WinDLL('kernel32', use_last_error=True)
ptr = c.c_void_p
for api in (k.LoadLibraryExW, k.FindResourceW, k.LoadResource, k.LockResource):
    api.restype = ptr
module = ptr(k.LoadLibraryExW(str(app.resolve()), None, 2))
assert module.value, c.get_last_error()
try:
    notes = ptr(k.FindResourceW(module, ptr(211), ptr(10)))
    assert notes.value, 'Missing offline release notes'
    data = c.string_at(k.LockResource(ptr(k.LoadResource(module, notes))), k.SizeofResource(module, notes))
    assert data == (base/'src/update_notes.txt').read_bytes()
    version, *changes = data.decode('utf8').splitlines()
    assert version == re.search(r'constexpr char version\[\]="([\d.]+)"',
                                 (base/'src/update.hpp').read_text(encoding='utf8'))[1]
    assert data.endswith(b'\n') and b'\r' not in data and 1 <= len(changes) <= 3
    assert all(s.strip() == s and 0 < len(s.encode('utf-16le')) <= 72 and '|' not in s for s in changes)
    print('Embedded release notes and version PASS')
    catalog = json.loads((base/'src/locale/messages.json').read_bytes())
    languages = catalog['languages']
    assert len(languages) == 10
    resources = list(zip([210, 201, 201, 202, 204, 208, 212], [*payloads, build/'help.txt', None]))
    resources += [(205, build/'7zip-26.06-norar/Lang/zh-cn.txt'), (206, build/'7zip-26.06-norar/Lang/zh-tw.txt')]
    resources += [(221+i, None) for i in range(len(languages))]
    for ident, file in resources:
        resource = ptr(k.FindResourceW(module, ptr(ident), ptr(10)))
        assert resource.value, (file, c.get_last_error())
        length = k.SizeofResource(module, resource)
        raw = c.string_at(k.LockResource(ptr(k.LoadResource(module, resource))), length)
        if 201 <= ident <= 204:
            with TemporaryDirectory(dir=build) as tmp:
                packed = Path(tmp) / (file.name + '.7z')
                packed.write_bytes(raw)
                data = subprocess.check_output([build/'7zip-26.06-norar/7z.exe', 'x', '-so', packed, file.name], timeout=30)
            assert data == file.read_bytes(), file
            continue
        size, crc = struct.unpack_from('<II', raw)
        if ident == 212:
            assert size == 40 + 256 * (1024 + 32)
        decoder = zlib.decompressobj(-15)
        data = decoder.decompress(raw[8:], size+1)
        assert decoder.eof and not decoder.unused_data and not decoder.unconsumed_tail
        assert len(data) == size and zlib.crc32(data) == crc, ident
        if ident == 212:
            assert struct.unpack_from('<IiiHHI', data) == (40, 256, 512, 1, 32, 0)
        elif ident >= 221:
            i = ident - 221
            guide = (base/'src/locale/help'/f'{languages[i]}.txt').read_bytes() if i else b'@help'
            expected = [row[i].encode('utf8') for row in catalog['messages']]
            assert data == b'\0'.join(expected + [guide, b'']), languages[i]
        else:
            assert data == file.read_bytes(), file
    print('Shared keys, translations and help for all 10 languages PASS')
finally:
    k.FreeLibrary(module)
assert (base/'src/manifest.xml').read_bytes() in binary
engine = build/'7zip-26.06-norar'
formats = subprocess.check_output([engine/'7z.exe', 'i'], timeout=30)
assert not re.search(rb'\bRar5?\b', formats, re.I)
assert re.search(rb'\s7z\s+7z\s', formats) and re.search(rb'\szip\s+zip\s', formats)
license_text = (engine/'License.txt').read_bytes()
assert license_text in binary and b'DISABLE_RAR=1' in license_text
assert all(term in license_text for term in (b'GNU LGPL', b'BSD 3-clause', b'BSD 2-clause'))
assert b'unRAR license restriction' not in binary
print('Embedded 7-Zip without RAR, LGPL/BSD notices PASS')
failures = [check(file) for file in [app, *payloads]]
if any(failures):
    raise SystemExit('Unexpected imports on Windows 7 x64')
