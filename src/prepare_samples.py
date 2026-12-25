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
    'test_read_format_rar5_encrypted.rar': '72B69A1D5F5757511E683A9207166C60E91CE0846AE446B8B332B085F9E0BA48',
    'test_read_format_rar3_lowdist_reset.rar': '45CA17D52B91A6F24C48FE5D79B04CB26052F7E1D732D8BF8E459C433540F916',
    'test_read_format_rar5_arm.rar': 'C5B149097C4F3E17239D80D6C9897C1A5AA98608D4F2E74E711BEA5EF8CA85DD',
    'test_read_format_rar5_fileattr.rar': '9BF9042149764B96DEDAAB105BB13782F2F01BF74AC13B727FA37CEC33FE28AF',
    'test_read_format_rar5_multiple_files.rar': '65305723965A55A89B7E120D54807C6AE30B69532712AA20D3934296799E923B',
    'test_read_format_rar5_multiple_files_solid.rar': '0AA2C652C06304DEDD93019663C1D52D5E85055D5FDB8045BFCC4345B90B4A0F',
    'test_read_format_rar5_solid.rar': '1149DDA288494AB6C954D0E3F2A8831318AAF9C69E7DA741729BB0C681F924B5',
    'test_read_format_rar5_stored_manyfiles.rar': '62687F5B5050C71A754F479DDA3803CB06359FDFA7AF4E62287ED4AC4ED38E8D',
    'test_read_format_rar5_win32.rar': 'F33F17C7B3F1A623BBA4F81B41565860AE9F1589DFAF7386E62A520543390C49',
    'test_read_format_rar_binary_data.rar': 'FCCF458E9A70E1D5B814CFBAD81DE52092FF865C07C82471B9EF68D8F1BC129F',
    'test_read_format_rar_multi_lzss_blocks.rar': '232593586009149311A21C2A3E509CE32C726322A9D971AEE6F55676A4CAEBF1',
    'test_read_format_rar_windows.rar': '8D689455E9ECD92C19426604E2360B5EF8EB023890FE46AABBE2864260B70FC9',
    'test_read_format_rar_filter.rar': 'B058412ADCD3329A868CB66561A224EB0ACF22AD2D380EF5D9E17E432A47D6A8',
    'test_read_format_rar5_unicode.rar': '062C77FB1D47EFBD5A468609A9C283ECB0B4CAE43B0F6778935C41A975CEDEE9',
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
            lines = response.read(2000000).splitlines()
        data = b''.join(binascii.a2b_uu(line) for line in lines[1:] if line and line != b'end')
    if hashlib.sha256(data).hexdigest().upper() != digest:
        raise ValueError('Checksum mismatch for ' + name)
    if not path.exists():
        path.write_bytes(data)
    print(name, 'OK')
