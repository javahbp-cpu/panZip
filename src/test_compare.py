"""Compare and export changed files with the shipped Windows command line."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import subprocess
import warnings
import zipfile

base = Path(__file__).resolve().parents[1]
app = base / os.environ.get('FENGZIP_TEST_BIN', 'panZip.exe')


def run(*args, ok=True):
    p = subprocess.run([app, *args], capture_output=True, timeout=30)
    assert p.returncode == (0 if ok else 1), (args, p.stderr.decode('utf-16le', 'replace'))
    return p.stdout.decode('utf8').splitlines()


def zip_file(path, items):
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
        for name, content in items:
            z.writestr(name, content)
    return path


with TemporaryDirectory(dir=base/'build', prefix='archive-diff-') as temp:
    root = Path(temp)
    old = zip_file(root/'旧版.zip', [('a.txt', b'old'), ('项目/b', b'same'), ('c', b'gone'), ('empty', b'')])
    new = zip_file(root/'新版.zip', [('d/e', b'new'), ('a.txt', b'ABC'), ('项目/b', b'same'), ('empty', b'')])
    expected = ['added=1', 'modified=1', 'removed=1', 'unknown=0', 'same=2',
                'added\td\\e', 'modified\ta.txt', 'removed\tc']
    assert run('--compare', old, new) == expected
    out = root/'结果'
    run('--delta', old, old, out)
    assert not out.exists()
    mark = b'[ZoneTransfer]\r\nZoneId=4\r\n'
    Path(str(new) + ':Zone.Identifier').write_bytes(mark)
    run('--delta', old, new, out)
    for name, content in [('a.txt', b'ABC'), ('d/e', b'new')]:
        assert (out/'新版'/name).read_bytes() == content
        assert Path(str(out/'新版'/name) + ':Zone.Identifier').read_bytes() == mark
    assert not (out/'新版/项目').exists() and not (out/'新版/c').exists()
    (out/'新版/a.txt').write_bytes(b'user')
    run('--delta', old, new, out)
    assert (out/'新版/a.txt').read_bytes() == b'user'
    assert (out/'新版 (2)/a.txt').read_bytes() == b'ABC'
    after = root/'only-deleted.zip'
    zip_file(after, [('项目/b', b'same')])
    run('--delta', new, after, out/'empty')
    assert not (out/'empty').exists()
    seven = root/'新版.7z'
    run('--extract', new, root/'expanded')
    run('--pack', seven, *(root/'expanded/新版').iterdir())
    assert run('--compare', old, seven) == expected
    run('--delta', old, seven, root/'seven')
    assert (root/'seven/新版/d/e').read_bytes() == b'new'
    for names in [('Same', 'same'), ('a', 'a/b'), ('a', '../b'), ('x', 'x')]:
        with warnings.catch_warnings():
            warnings.simplefilter('ignore', UserWarning)
            bad = zip_file(root/'invalid.zip', [(name, b'bad') for name in names])
        run('--delta', new, bad, out/'bad', ok=False)
        assert not (out/'bad').exists()
    print('Archive comparison, cross-format delta, no-op, changed CRC and unsafe names PASS')
