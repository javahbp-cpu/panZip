"""Download the optional, pinned libarchive test fixtures. No samples are executed."""
import binascii
import hashlib
import pathlib
import urllib.request

dest = pathlib.Path(__file__).resolve().parents[1] / 'build' / 'v11'
dest.mkdir(exist_ok=True, parents=True)
ref = '2d3a853910193791ca11e71784542603e17f4924'
prefix = f'https://raw.githubusercontent.com/libarchive/libarchive/{ref}/libarchive/test/'
samples = {
    'test_read_format_rar_compress_normal.rar': '7D32E2EF511D0ADE372345440838165DF828197EFF4D7816880DAFDE690CCE03',
    'test_read_format_rar_noeof.rar': 'B42C3BDFD96EAC9C3AB336B04B3B65D01A26ACA099DE4FAE2B7D77372B83B4CC',
    'test_read_format_rar.rar': 'D421B86F6290AEFAD61B2A36737253B2B30FE27C156BD95ABFC230F24FE0307E',
    'test_read_format_rar5_compressed.rar': '68F9D7E2662CD5BC5607BA9C6BF1EDBF121CF3B08011A7D8643091791750A7C8',
    'test_read_format_rar5_stored.rar': '35D75E315D164D2E329AFC28F7D844F013271B4FCFFD4DDD78EFCDD114A383A7',
}
for name, digest in samples.items():
    path = dest / name
    if path.exists():
        data = path.read_bytes()
    else:
        with urllib.request.urlopen(prefix + name + '.uu', timeout=20) as response:
            lines = response.read(1000000).splitlines()
        data = b''.join(binascii.a2b_uu(line) for line in lines[1:] if line and line != b'end')
    if hashlib.sha256(data).hexdigest().upper() != digest:
        raise ValueError('Checksum mismatch for ' + name)
    if not path.exists():
        path.write_bytes(data)
    print(name, 'OK')
