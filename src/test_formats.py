import hashlib,os,pathlib,subprocess,tempfile,struct,json,binascii
base=pathlib.Path(__file__).resolve().parents[1]
app=base/os.environ.get("FENGZIP_TEST_BIN","panZip.exe")
samples=base/'build/v11'
def check(a,d,ok=True):
    p=subprocess.run([app,'--extract',a,d],capture_output=True,timeout=40)
    assert p.returncode==(0 if ok else 1),(a,p.stderr.decode('utf-16le',errors='replace'))
    if not ok:return
    files=[p for p in d.rglob('*') if p.is_file()]
    assert len(files)==1,files
    return files[0].read_bytes()
with tempfile.TemporaryDirectory(dir=base/'build') as tmp:
    root=pathlib.Path(tmp)
    data=b'FengZip test payload!!'
    # SHA-256 of the original files decoded by stock 7-Zip 26.06.
    for name,digest in {
        'test_read_format_rar_noeof':'5a5f16e01faf8adf92eb4499a2d3e93010c4b41dbb7f698f4a8466d9f58e6dd2',
        'test_read_format_rar5_stored':'fef9ad8cf601b43f76c6320075f62267c6e5c0a526d750a70b80c919a4a0aad8',
        'test_read_format_rar5_compressed':'588870a2dade35c2650fbb7898c9a9c7f21fce7c281198604e8d0c9737f2c375',
    }.items():
        a=samples/(name+'.rar')
        assert hashlib.sha256(check(a,root/name)).hexdigest()==digest
        print(name,'PASS',flush=True)
    for name in ['test_read_format_rar','test_read_format_rar_compress_normal']:
        check(samples/(name+'.rar'),root/name,False)
        print(name,'link rejected PASS',flush=True)
    header=json.dumps({'files':{'test':{'files':{'file.txt':{'offset':'0','size':len(data)}}}}}).encode()
    padded=(len(header)+3)//4*4
    (root/'demo.asar').write_bytes(struct.pack('<4I',4,padded+8,padded+4,len(header))+header.ljust(padded,b'\0')+data)
    line=binascii.b2a_uu(data,backtick=True).strip(b'\n')
    for ext in ['uu','uue','xxe']:
        payload=line
        if ext=='xxe':
            alphabet=b'+-0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz'
            payload=bytes(alphabet[(v-32)&63] for v in line)
        (root/('demo.'+ext)).write_bytes(b'begin 644 file.txt\n'+payload+b'\nend\n')
    (root/'demo.br').write_bytes(bytes.fromhex('8b0a8046656e675a69702074657374207061796c6f6164212103'))
    (root/'demo.lz4').write_bytes(bytes.fromhex('04224d186070731600008046656e675a69702074657374207061796c6f6164212100000000'))
    for ext in ['asar','br','lz4','uu','uue','xxe']:
        assert check(root/('demo.'+ext),root/ext)==data
        print(ext,'roundtrip PASS',flush=True)
    for ext in ['br','lz4','uu','uue','xxe']:
        bad=root/('bad.'+ext)
        bad.write_bytes((root/('demo.'+ext)).read_bytes()[:-4])
        check(bad, root/('invalid-'+ext), False)
        assert not (root/('invalid-'+ext)).exists()
    frame=(root/'demo.lz4').read_bytes()
    (root/'multiple.lz4').write_bytes(frame*3)
    assert check(root/'multiple.lz4',root/'frames')==data*3
    print('Truncated inputs rejected and concatenated LZ4 frames decoded PASS')
    # 目录解析失败时不发布结果
    (root/'bad.asar').write_bytes(b'broken')
    check(root/'bad.asar',root/'invalid',False)
    assert not (root/'invalid').exists()
    print('Malformed ASAR rejected PASS')
