"""panZip Windows smoke and integrity tests. Uses only a disposable directory."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os, subprocess, tarfile, warnings, zipfile
base=Path(__file__).resolve().parents[1]
app=base/os.environ.get('FENGZIP_TEST_BIN','panZip.exe')
def call(*args,ok=True):
    p=subprocess.run([app,*args],capture_output=True,timeout=90)
    assert (p.returncode==0 if ok else p.returncode==1),(args,p.returncode,p.stderr.decode('utf-16le',errors='replace'))
def contents(root):
    return {p.relative_to(root):p.read_bytes() if p.is_file() else None for p in root.rglob('*')}
def zone(path):
    return Path(str(path)+':Zone.Identifier')
def has_stream(path):
    # 部分 NTFS 环境对空文件的不存在数据流也返回 exists()，以实际打开为准。
    try:
        with path.open('rb'):
            return True
    except FileNotFoundError:
        return False
internet=b'[ZoneTransfer]\r\nZoneId=3\r\nHostUrl=https://example.invalid/test\r\n'
restricted=b'[ZoneTransfer]\r\nZoneId=4\r\n'
with TemporaryDirectory(dir=base/'build') as tmp:
    root=Path(tmp)
    src=root/'样本 🌱'
    nested=src/'A & B';nested.mkdir(parents=True)
    (nested/'empty').mkdir()
    (nested/'read me.txt').write_text('中文 / UTF-8\nHello world',encoding='utf8')
    (src/'空文件').touch()
    (src/'随机.bin').write_bytes(os.urandom(2**20))
    (src/'可压缩.txt').write_bytes(b'abc'*200000)
    fixtures=base/'build/v11'
    fixtures.mkdir(exist_ok=True)
    with zipfile.ZipFile(fixtures/'c.zip','w') as f:
        f.writestr('file.txt','data')
        f.comment=b'first line\nsecond line'
    with zipfile.ZipFile(fixtures/'comments.zip','w') as f:
        f.comment='整包注释\n第二行 🌱'.encode()
        info=zipfile.ZipInfo('资料/说明.txt',(2026,12,29,10,11,12))
        info.comment='第一行\r\n第二行'.encode()
        f.writestr(info,b'first')
        info=zipfile.ZipInfo('资料/next.txt',(2026,12,29,10,11,12))
        info.comment=b'last note'
        f.writestr(info,b'second')
    with zipfile.ZipFile(fixtures/'long-comment.zip','w') as f:
        f.writestr('kept.txt',b'kept')
        # A ZIP marker inside the comment is not the end record.
        f.comment=b'a'*37000+b'PK\x05\x06'+b'z'*28531
    call('--test',fixtures/'comments.zip')
    call('--test',fixtures/'long-comment.zip')
    print('ZIP archive, per-entry and 65535-byte comments PASS')
    truncated=fixtures/'cut.zip'
    with zipfile.ZipFile(truncated,'w',zipfile.ZIP_DEFLATED) as f:
        f.writestr('first.txt','First file')
        f.writestr('second.txt','Second file')
    orig=truncated.read_bytes()
    truncated.write_bytes(orig[:orig.index(b'PK\x01\x02')])
    for ext in ['.zip','.7z']:
        arc=root/('new'+ext)
        call('--pack',arc,src)
        call('--test',arc)
        out=root/ext[1:]
        call('--extract',arc,out)
        assert contents(src)==contents(out/src.name)
        zone(arc).write_bytes(internet)
        Path(str(arc)+':unrelated').write_bytes(b'not a zone')
        call('--extract',arc,out)
        marked=out/(src.name+' (2)')
        assert contents(src)==contents(marked)
        for item in (out/src.name).rglob('*'):
            copy=marked/item.relative_to(out/src.name)
            assert not has_stream(zone(item)) and not has_stream(Path(str(copy)+':unrelated'))
            if item.is_file():
                assert zone(copy).read_bytes()==internet
                assert item.stat().st_mtime_ns==copy.stat().st_mtime_ns
        assert zone(arc).read_bytes()==internet
        old=arc.read_bytes()
        call('--pack',arc,src)
        assert arc.read_bytes()==old and (root/('new (2)'+ext)).exists()
        print(ext,'roundtrip + same name + Mark of the Web PASS')
    with zipfile.ZipFile(root/'new.zip') as f:
        assert f.testzip() is None and f.getinfo(src.name+'/A & B/empty/').is_dir()
        assert f.getinfo(src.name+'/可压缩.txt').compress_type==zipfile.ZIP_DEFLATED
        assert f.getinfo(src.name+'/随机.bin').compress_type==zipfile.ZIP_STORED
        assert f.read(src.name+'/A & B/read me.txt')==(nested/'read me.txt').read_bytes()
    subprocess.run([base/'build/7zip-26.06-norar/7z.exe','t',root/'new.zip'],capture_output=True,check=True)
    # The worker must keep archive indices intact even when the output names change.
    for suffix in ('.zip','.zipx'):
        repeated=root/('repeated'+suffix)
        with warnings.catch_warnings(), zipfile.ZipFile(repeated,'w',zipfile.ZIP_DEFLATED) as z:
            warnings.filterwarnings('ignore',message='Duplicate name:')
            for item,data in [('资料.txt',b'old'),('资料.txt',b'new'),('资料 (2).txt',b'keep'),
                              ('Docs/file.txt',b'first'),('docs/FILE.txt',b'second'),('Docs/',''),('docs/','')]:
                z.writestr(item,data)
        zone(repeated).write_bytes(internet)
        target=root/('repeated-out'+suffix)
        call('--test',repeated)
        call('--extract',repeated,target)
        result=target/'repeated'
        files={p.relative_to(result).as_posix():p.read_bytes() for p in result.rglob('*') if p.is_file()}
        assert files=={'资料.txt':b'old','资料 (2).txt':b'keep','资料 (3).txt':b'new',
                       'Docs/file.txt':b'first','docs (2)/FILE.txt':b'second'},files
        assert all(zone(result/p).read_bytes()==internet for p in files)
    print('Duplicate Deflate entries, numbered siblings, case-only directories and origin PASS')
    # A ZIP does not need an explicit record for each parent directory.
    for suffix,method in [('.zip',zipfile.ZIP_DEFLATED),('.zipx',zipfile.ZIP_DEFLATED),
                          ('.jar',zipfile.ZIP_STORED),('.apk',zipfile.ZIP_DEFLATED),
                          ('.xpi',zipfile.ZIP_DEFLATED),('.cbz',zipfile.ZIP_DEFLATED),
                          ('.zip',zipfile.ZIP_BZIP2),('.zipx',zipfile.ZIP_LZMA)]:
        for reverse in (False,True):
            items=[('说明 docs.txt',b'file'),('说明 docs.txt/child.txt',b'child')]
            if reverse:items.reverse()
            items.extend([('说明 docs.txt (2)/keep',b'keep'),('说明 docs (2).txt',b'keep-file'),
                          ('More/X/a.txt',b'A'),('more/Y/b.txt',b'B')])
            arc=root/(f'parents-{method}-{int(reverse)}'+suffix)
            with zipfile.ZipFile(arc,'w',method) as z:
                for name,data in items:z.writestr(name,data)
            zone(arc).write_bytes(internet)
            target=root/('out-'+arc.name)
            call('--test',arc)
            call('--extract',arc,target)
            result=target/arc.stem
            files={p.relative_to(result).as_posix():p.read_bytes() for p in result.rglob('*') if p.is_file()}
            assert files=={('说明 docs (3).txt' if reverse else '说明 docs.txt'):b'file',
                           ('说明 docs.txt/child.txt' if reverse else '说明 docs.txt (3)/child.txt'):b'child',
                           '说明 docs.txt (2)/keep':b'keep','说明 docs (2).txt':b'keep-file',
                           'More/X/a.txt':b'A','more (2)/Y/b.txt':b'B'},files
            assert all(zone(result/p).read_bytes()==internet for p in files)
    print('Implicit ZIP and ZIPX parents, both orders, Deflate, BZip2, LZMA and origin PASS')
    print('JAR, APK, XPI and CBZ parent collisions and origin PASS')
    # Normal ZIP path fits MAX_PATH, but its stream name crosses the limit.
    if len(str(root))<240 and root.drive.endswith(':'):
        long_zip=root/('x'*(248-len(str(root)))+'.zip')
        with zipfile.ZipFile(long_zip,'w') as f:
            f.writestr('one.txt',b'ok')
        Path('\\\\?\\'+str(zone(long_zip))).write_bytes(internet)
        call('--extract',long_zip,root/'long-source')
        assert zone(root/'long-source/one.txt').read_bytes()==internet
    # The published file fits, while the temporary extraction/resume directory adds over 40 characters.
    if len(str(root))<195 and root.drive.endswith(':'):
        deep=root/'deep.zip'
        name='x'*(236-len(str(root/'output'/'dir')))+'.txt'
        with zipfile.ZipFile(deep,'w') as f:
            f.writestr('dir/'+name,b'keep')
        zone(deep).write_bytes(internet)
        for mode,folder in [('--extract','output'),('--resume','resumed')]:
            target=root/folder
            run_path=target/'dir'/name
            assert len(str(run_path))<244 and len(str(run_path))+40>=260
            call(mode,deep,target)
            assert run_path.read_bytes()==b'keep' and zone(run_path).read_bytes()==internet
            assert list(target.iterdir())==[target/'dir']
        print('Long staging and resume paths with Mark of the Web PASS')
    call('--pack',root/'duplicate.zip',src,src,ok=False)
    assert not (root/'duplicate.zip').exists()
    batch=root/'batch';batch.mkdir()
    for i in range(3):
        (batch/str(i)).write_bytes(bytes([i])*(24<<20))
    call('--pack',root/'batch.zip',batch)
    (batch/'large').write_bytes(b'x'*((32<<20)+1))
    call('--pack',root/'fallback.zip',batch)
    for name,count in [('batch',3),('fallback',4)]:
        with zipfile.ZipFile(root/(name+'.zip')) as f:
            files=[x for x in f.infolist() if not x.is_dir()]
            assert len(files)==count and all(f.read(x)==(root/x.filename).read_bytes() for x in files)
    print('ZIP interoperability, duplicates, multiple batches and streamed large file PASS')
    z=root/'flat.zip'
    with zipfile.ZipFile(z,'w',zipfile.ZIP_DEFLATED) as f:
        for i in range(500):f.writestr(f'第{i}号.txt',str(i))
        with f.open('大文件头.txt','w',force_zip64=True) as w:w.write(b'zip64')
    call('--extract',z,root/'flat-check')
    assert (root/'flat-check/flat/大文件头.txt').read_bytes()==b'zip64'
    assert len(contents(root/'flat-check/flat'))==501
    print('501 files + ZIP64 local header PASS')
    for n in (8,16,24,64,65):
        check=subprocess.run([app,'--threads='+str(n),'--test',z],capture_output=True,timeout=45)
        if n==65:
            assert check.returncode==2
        else:
            assert check.returncode==0 and check.stdout.strip()==f'zip_workers={n}'.encode(),check
    print('8/16/24/64 ZIP workers and invalid limit PASS')
    z=root/'bad.zip'
    with zipfile.ZipFile(z,'w') as f:
        f.writestr('good.txt',b'good')
        f.writestr('bad.txt',b'corrupted-by-test')
    z.write_bytes(z.read_bytes().replace(b'corrupted-by-test',b'CORRUPTED-BY-TEST'))
    call('--test',z,ok=False)
    out=root/'bad-out'
    call('--extract',z,out,ok=False)
    assert not list(out.iterdir())
    print('CRC failure + cleanup PASS')
    for name in ['../no.txt','foo/bar/../../no.txt','CON.txt','sample.txt:ads']:
        with zipfile.ZipFile(z,'w') as f:f.writestr(name,b'test')
        call('--extract',z,out,ok=False)
        assert not (root/'no.txt').exists()
    print('unsafe names blocked PASS')
    encrypted=root/'protected.7z'
    subprocess.run([base/'build/7zip-26.06-norar/7z.exe','a','-ppanZipDummyTestOnly','-mhe=on',encrypted,src],capture_output=True,check=True)
    call('--extract',encrypted,out,ok=False)
    print('encrypted directory not silently read PASS')


    for ext in ['tar','tgz','tbz2','txz','tar.gz','tar.xz','tar.bz2','gz','xz','bz2','iso','exe','zipx','lzh']:
        single=ext in ('gz','xz','bz2')
        arc=root/('archive.'+ext)
        target=root/('result-'+ext)
        legacy=root/'普通目录'
        legacy.mkdir(exist_ok=True)
        (legacy/'中文内容.txt').write_bytes(b'abcd'*12000)
        (legacy/'second.bin').write_bytes(b'\x00\x01')
        files=(legacy/'中文内容.txt') if single else legacy
        # 系统 tar 和传统 LZH 依赖当前 Windows 环境。独立验证中文支持，再检查失败清理及英文往返。
        if ext in ('iso','lzh'):
            names_ok=True
            if ext=='iso':
                tar_exe=Path(os.environ['SystemRoot'])/'System32/tar.exe'
                if not tar_exe.is_file():
                    call('--pack',arc,files,ok=False)
                    assert not arc.exists()
                    print('ISO creation unavailable without system tar, no output PASS')
                    continue
                probe=subprocess.run([tar_exe,'-cf',root/'probe.iso','--format','iso9660','--',legacy.name],
                                     cwd=root,stdin=subprocess.DEVNULL,capture_output=True,
                                     creationflags=subprocess.CREATE_NO_WINDOW,timeout=30)
                names_ok=probe.returncode==0
                if not names_ok:
                    print('System tar failed on Chinese names',probe.returncode,probe.stderr[:300],flush=True)
            else:
                try:
                    (legacy.name+'/中文内容.txt').encode('mbcs')
                except UnicodeEncodeError:
                    names_ok=False
            if not names_ok:
                call('--pack',arc,files,ok=False)
                assert not arc.exists()
                print(ext,'unsupported names rejected without output PASS',flush=True)
                legacy=root/'plain'
                legacy.mkdir(exist_ok=True)
                (legacy/'contents.txt').write_bytes(b'abcd'*12000)
                (legacy/'second.bin').write_bytes(b'\\x00\\x01')
                files=legacy
        call('--pack',arc,files)
        call('--test',arc)
        call('--extract',arc,target)
        if single:assert next(target.iterdir()).read_bytes()==files.read_bytes(),ext
        else:assert contents(target/legacy.name)==contents(legacy),(ext,list(contents(target)))
        if ext.startswith('tar.'):
            original=arc.read_bytes()
            call('--pack',arc,files)
            numbered=root/('archive (2).'+ext)
            assert arc.read_bytes()==original and numbered.is_file()
            # 强制使用指定的外层解码器，避免自动检测掩盖后缀与内容不符。
            with tarfile.open(numbered,'r:'+ext.split('.')[1]) as tar:
                for item in legacy.iterdir():
                    assert tar.extractfile(legacy.name+'/'+item.name).read()==item.read_bytes()
            print(ext,'numbering + independent tar reader PASS',flush=True)
        print(ext,'roundtrip PASS',flush=True)
    before=root/'unusable.zip'
    with zipfile.ZipFile(before,'w') as f:
        f.writestr('ok.txt',b'unharmed')
        f.writestr('corrupt.txt',b'CORRUPT ME')
    data=before.read_bytes().replace(b'CORRUPT ME',b'CORRUPT IT')
    before.write_bytes(data)
    zone(before).write_bytes(internet)
    call('--repair',before,root/'rescued')
    assert before.read_bytes()==data
    recovered=root/'rescued/unusable.recover.zip'
    assert zone(recovered).read_bytes()==internet
    with zipfile.ZipFile(recovered) as f:
        assert f.namelist()==['ok.txt'] and f.read('ok.txt')==b'unharmed'
    call('--extract',recovered,root/'reopened')
    assert zone(root/'reopened/ok.txt').read_bytes()==internet
    print('selective CRC repair PASS')
    # 省略中央目录时同样按本地头逐项恢复。损坏、加密或不支持的项不能占用好文件的名字。
    rescue=root/'rescue.zip'
    with zipfile.ZipFile(rescue,'w') as z, warnings.catch_warnings():
        warnings.simplefilter('ignore',UserWarning)
        z.writestr('report.txt',b'FLIP ME')
        z.writestr('REPORT.txt',b'first')
        z.writestr('report.txt',b'second',compress_type=zipfile.ZIP_DEFLATED)
        z.writestr('report (2).txt',b'reserved')
        z.writestr('docs',b'file')
        z.writestr('docs/a.txt',b'a')
        z.writestr('Docs/a.txt',b'b')
        z.writestr('docs (2)/keep',b'keep')
        z.writestr('unsupported',b'skip',compress_type=zipfile.ZIP_BZIP2)
        end=z.start_dir
    original=rescue.read_bytes().replace(b'FLIP ME',b'BAD CRC',1)
    for kind,raw in [('full',original),('local',original[:end])]:
        rescue.write_bytes(raw)
        zone(rescue).write_bytes(internet)
        target=root/('saved-'+kind)
        call('--repair',rescue,target)
        assert rescue.read_bytes()==raw
        saved=target/'rescue.recover.zip'
        assert list(target.iterdir())==[saved] and zone(saved).read_bytes()==internet
        with zipfile.ZipFile(saved) as z:
            actual={e.filename:z.read(e) for e in z.infolist() if not e.is_dir()}
            assert z.testzip() is None and actual=={
                'REPORT.txt':b'first','report (3).txt':b'second','report (2).txt':b'reserved',
                'docs':b'file','docs (3)/a.txt':b'a','Docs (4)/a.txt':b'b','docs (2)/keep':b'keep'}
    print('ZIP repair with and without central directory, CRC, duplicates, parents and origin PASS')
    # 只有 Python 验证和清理时使用扩展路径。传给 panZip 的全是普通盘符路径。
    with TemporaryDirectory(dir='\\\\?\\'+str(root)) as longdir:
        disk=Path(longdir)
        regular=Path(longdir[4:])
        deep=Path('x'*130)/('y'*130)
        leaf='a'*246+'🌱abc.txt'
        with zipfile.ZipFile(disk/'long.zip','w') as z:
            z.writestr(leaf,b'one')
        zone(disk/'long.zip').write_bytes(internet)
        for operation in ('--extract','--resume','--extract'):
            call(operation,regular/'long.zip',regular/deep)
        names={leaf,'a'*246+' (2).txt','a'*246+' (3).txt'}
        assert {p.name for p in (disk/deep).iterdir()}==names
        for p in (disk/deep).iterdir():
            assert p.read_bytes()==b'one' and zone(p).read_bytes()==internet
        packed=regular/deep/'packed.zip'
        call('--pack',packed,regular/deep/leaf)
        call('--test',packed)
        zone(disk/deep/'packed.zip').write_bytes(internet)
        call('--repair',packed,regular/deep/'out')
        recovered=disk/deep/'out'/'packed.recover.zip'
        assert zone(recovered).read_bytes()==internet
        with zipfile.ZipFile(recovered) as z:assert z.read(leaf)==b'one'
        assert not list(disk.rglob('.fz-*'))
    print('Ordinary long paths, pack, test, repair, resume, UTF-16 numbering and cleanup PASS')
    multi=root/'volume.7z'
    subprocess.run([base/'build/7zip-26.06-norar/7z.exe','a','-v250k',multi,src],capture_output=True,check=True)
    first=root/'volume.7z.001'
    zone(root/'volume.7z.002').write_bytes(restricted)
    zone(root/'volume.7z.003').write_bytes(internet)
    call('--test',first)
    call('--extract',first,root/'split')
    assert contents(src)==contents(root/'split'/src.name)
    assert zone(root/'split'/src.name/'空文件').read_bytes()==restricted
    print('split volume + most restrictive zone PASS')
