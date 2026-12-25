"""Download the optional, pinned libarchive and rarfile test fixtures. No samples are executed."""
import binascii
import hashlib
import pathlib
import urllib.request

dest = pathlib.Path(__file__).resolve().parents[1] / 'build' / 'v11'
dest.mkdir(exist_ok=True, parents=True)
ref = '2d3a853910193791ca11e71784542603e17f4924'
prefix = f'https://raw.githubusercontent.com/libarchive/libarchive/{ref}/libarchive/test/'
rarfile = 'https://raw.githubusercontent.com/markokr/rarfile/d2f7df6fc843dae356fd6b0a85971dc36fd6e757/test/files/'
samples = {
    'rar3-comment-hpsw.rar': '29C61403D1E7CEC0B15EB7E33CFA217CEBD56BF1A4A78A2642715ECA474350B2',
    'rar3-comment-psw.rar': 'FFB9B41571AC4D56EBF9A5CE5323740EA6150D66823B66ABF7566F8DD2639803',
    'rar5-hpsw.rar': '9AFF93DFD85B1E44DAEEF233105831999A2076299997B7790E1CF1FD557A4457',
    'rar5-psw.rar': 'B6840E95152A1C3B5ACD736DC34F988509866F04158B67DA1B5A29E166A31355',
    'rar3-old.rar': '57F57C2D61F4A6B437CBB38FBABECB42E6F826B5D3CE952D6E74CBBC7D5DCD71',
    'rar3-old.r00': 'F0741E5CBA62F81280136D841318AF1A448C1D446D931C34039D0B4C834DAB42',
    'rar3-old.r01': 'C0BD5BF9D02916B2AA23661E1448833BAB3E96CC244189AE3FFDBA9909D6D9A5',
    'rar3-vols.part1.rar': '5A89FE55B4D9D32882544BD1D9B6F46134C80AA52939129B2B5DE673DFBEB9C8',
    'rar3-vols.part2.rar': 'ABBE9191D7A8E0B165B6AF24784CD5541B0DE4CFB9C252FBE6DEF46FB5A9619F',
    'rar3-vols.part3.rar': '3EF3D6BA040B47D9F89210CB877FCF20166BF2B6299361459B5466248FB722BE',
    'rar5-vols.part1.rar': 'C997E965AD319646E3BEAD59B372A9BD87459AA471C8BC8AD02267D43E328C2F',
    'rar5-vols.part2.rar': '484343C1CA19E1EAC8103946F1C0E7746D6DF5D995F8F55395F03786AD34E709',
    'rar5-vols.part3.rar': '0B117CF1CB7B46877124D5F07EBC45580B4A5FEADC24F5578196036A32C9EADC',
    'rar202-comment-nopsw.rar': '16715EAF4163092733579F8A616E83A78E3FEAE2B8BAE15B1538BC88BF0DBC86',
    'test_read_format_rar4_encrypted.rar': 'C30DC6D10E59AAAB1C863AFA469D188C644A22D67D6E50AC7CA887E520F5FC8B',
    'test_read_format_rar4_encrypted_filenames.rar': '0201A8CD86C15C117C7541D841C36C0DBABB4824396F19889DB5F7D5364E7EF9',
    'test_read_format_rar4_solid_encrypted.rar': '428D44A21042069BBC1891C30A66C48F55540AA37DD8B7FF92C39C5914E3A4A6',
    'test_read_format_rar4_solid_encrypted_filenames.rar': '867341376D5B9A922EC3283C8111821B0435E4CBC493EFDE8B5083AE3B5ED340',
    'test_read_format_rar5_encrypted_filenames.rar': 'B2B98004C9CBF4F2A4000380AD47A16DEA99F2D50835B1602C40D724EB82C300',
    'test_read_format_rar5_solid_encrypted.rar': '307DE6B76F6B7CC3A221975E14B8A6D7A6B87A30FD1EE7A0E08E4333724E5657',
    'test_read_format_rar5_solid_encrypted_filenames.rar': '61BCC1272CC827FE607F0388D19F8D48C54AF9B2CDB7BC0E32EBD2E369C0847E',
    'test_read_format_rar_ppmd_lzss_conversion.rar': '1C75B4B35D0F381B46918B4FF26B6579CBFC18B8E3C78D39CE3B5A97AF606183',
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
    elif name.startswith('rar'):
        with urllib.request.urlopen(rarfile + name, timeout=30) as response:
            data = response.read(2000000)
    else:
        with urllib.request.urlopen(prefix + name + '.uu', timeout=20) as response:
            lines = response.read(2000000).splitlines()
        data = b''.join(binascii.a2b_uu(line) for line in lines[1:] if line and line != b'end')
    if hashlib.sha256(data).hexdigest().upper() != digest:
        raise ValueError('Checksum mismatch for ' + name)
    if not path.exists():
        path.write_bytes(data)
    print(name, 'OK')
