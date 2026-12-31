"""Run against a native binary or a cross-architecture launcher."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile
import tarfile
import io
import stat

exe = sys.argv[1:] or ['./panzip']
def run(*args, password=None, ok=True):
    cmd = exe + (['--password-stdin'] if password is not None else []) + list(args)
    p = subprocess.run(cmd, input=password, capture_output=True, timeout=90)
    assert (p.returncode == 0 if ok else p.returncode == 1), (cmd, p.returncode, p.stderr[-800:])
    return p.stdout

def contents(folder):
    return {str(p.relative_to(folder)): p.read_bytes() if p.is_file() else None for p in folder.rglob('*')}

with tempfile.TemporaryDirectory() as d:
    root = Path(d)
    src = root/'目录 & Linux'
    (src/'empty').mkdir(parents=True)
    (src/'测试.txt').write_text('panZip Linux\n', encoding='utf-8')
    (src/'random').write_bytes(os.urandom(275000))
    (src/'zero').touch()
    (src/'repeat').write_bytes(b'0123456789'*85000)
    os.environ.setdefault('QT_QPA_PLATFORM','offscreen')
    run('--ui-test')
    print('UI startup PASS',flush=True)
    for name, copy in [('.gitignore','.gitignore (2)'),('.config.json','.config (2).json'),
                       ('bundle.tar.gz','bundle (2).tar.gz')]:
        arc=root/'names.zip'
        with zipfile.ZipFile(arc,'w') as z:z.writestr(name,b'new')
        dest=root/('existing-'+name)
        dest.mkdir()
        (dest/name).write_bytes(b'original')
        run('--extract',arc,dest)
        assert contents(dest)=={name:b'original',copy:b'new'}
    print('Hidden files and compound extensions keep both names PASS',flush=True)
    for ext in ['zip','7z','tar','tar.gz']:
        arc=root/('包.'+ext)
        run('--pack',arc,src)
        run('--test',arc)
        assert '测试.txt'.encode() in run('--list',arc)
        out=root/('out-'+ext)
        run('--extract',arc,out)
        assert contents(out/src.name)==contents(src), contents(out).keys()
        run('--extract',arc,out)
        assert contents(out/(src.name+' (2)'))==contents(src)
        print(ext,'roundtrip and keep both PASS',flush=True)
    secure=root/'secure.zip'
    key='测试 password'.encode()
    run('--pack',secure,src,password=key)
    run('--extract',secure,root/'bad',password=b'wrong',ok=False)
    assert not contents(root/'bad')
    run('--extract',secure,root/'read',password=key)
    assert contents(root/'read'/src.name)==contents(src)
    print('AES-256 ZIP PASS',flush=True)
    a=root/'many.zip'
    with zipfile.ZipFile(a,'w',zipfile.ZIP_DEFLATED) as z:
        for i in range(132):z.writestr('p/'+str(i), ('item-'+str(i))*500)
    for n in (0,65):
        assert subprocess.run(exe+[f'--threads={n}','--test',a],timeout=30).returncode==2
    def workers(*args, **kwargs):
        return int(run(*args, **kwargs).split()[0].split(b'=')[1])
    assert 1 <= workers('--test', a) <= 2
    assert 1 <= workers('--extract', a, root/'auto') <= 4
    assert b'workers=64 ' in run('--threads=64','--extract',a,root/'many')
    assert contents(root/'auto') == contents(root/'many')
    for i in range(132):
        assert (root/'many'/'p'/str(i)).read_text()==('item-'+str(i))*500
    # 自动模式下，加密小文件沿用普通大文件的并行度。
    small = root/'small'
    small.mkdir()
    larger = root/'larger.zip'
    with zipfile.ZipFile(larger,'w') as z:
        for i in range(8):
            (small/str(i)).write_bytes(b'small')
            z.writestr(str(i),b'a'*4097)
    encrypted = root/'small.zip'
    run('--pack',encrypted,small,password=key)
    assert workers('--test',encrypted,password=key)==workers('--test',larger)
    with zipfile.ZipFile(a,'w') as z:z.writestr('ok',b'payload')
    assert b'workers=1 ' in run('--threads=64','--test',a)
    a.write_bytes(a.read_bytes().replace(b'payload',b'damaged'))
    run('--extract',a,root/'bad',ok=False)
    assert not contents(root/'bad')
    for unsafe in ['../outside','/absolute','d/../../outside','foo\\..\\outside']:
        with zipfile.ZipFile(a,'w') as z:z.writestr(unsafe,b'payload')
        run('--extract',a,root/'bad',ok=False)
    with zipfile.ZipFile(a,'w') as z:
        link=zipfile.ZipInfo('symlink')
        link.create_system=3
        link.external_attr=(stat.S_IFLNK|0o777)<<16
        z.writestr(link,b'../outside')
    run('--extract',a,root/'bad',ok=False)
    with tarfile.open(root/'link.tar','w') as t:
        info=tarfile.TarInfo('link')
        info.type=tarfile.SYMTYPE
        info.linkname='../outside'
        t.addfile(info)
    run('--extract',root/'link.tar',root/'bad',ok=False)
    assert not (root/'outside').exists() and not contents(root/'bad')
    print('64 workers, CRC, cleanup, unsafe paths and links PASS',flush=True)
