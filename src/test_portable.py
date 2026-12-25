"""Run the release binary in isolation under a non-elevated Windows account."""
import ctypes
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

base = Path(__file__).resolve().parents[1]
binary = base / os.environ.get('FENGZIP_TEST_BIN', 'panZip.exe')
if ctypes.windll.shell32.IsUserAnAdmin():
    raise SystemExit('Run the portability check from a non-elevated terminal.')

with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    app_dir = root / '独立 下载'
    scratch = root / '临时 目录'
    app_dir.mkdir()
    scratch.mkdir()
    app = app_dir / '便携 压缩.exe'
    shutil.copyfile(binary, app)
    env = {k: v for k, v in os.environ.items()
           if not k.upper().startswith(('JAVA', 'JDK', 'JRE', 'CLASSPATH', '_JAVA'))}
    env.update(PATH=str(Path(os.environ['SystemRoot']) / 'System32'),
               TMP=str(scratch), TEMP=str(scratch), FENGZIP_TEST_BIN=str(app))
    for script in ['test.py', 'test_formats.py']:
        subprocess.run([sys.executable, base/'src'/script], env=env, cwd=app_dir, check=True)
        assert not list(scratch.iterdir()), list(scratch.iterdir())

    def invoke(*args):
        p = subprocess.run([app, *args], env=env, cwd=app_dir, capture_output=True, timeout=60)
        assert p.returncode == 0, p.stderr.decode('utf-16le', errors='replace')

    src = root / 'data'
    src.mkdir()
    (src/'empty').mkdir()
    (src/'zero').touch()
    (src/'repeat.bin').write_bytes(bytes(range(256)) * 4096)
    (src/'random.bin').write_bytes(os.urandom(262144))
    arc = root / 'large.lzh'
    invoke('--pack', arc, src)
    blob = arc.read_bytes()
    assert b'-lh7-' in blob and b'-lh0-' in blob and len(blob) < 400000
    with ThreadPoolExecutor(max_workers=3) as pool:
        list(pool.map(lambda i: invoke('--test', arc), range(3)))
    # 用独立目录中的 7-Zip 命令行核对跨块、压缩和存储两条写入路径。
    dest = root / 'verified'
    subprocess.run([base/'build/7zip-26.06-norar/7z.exe', 'x', '-o'+str(dest), arc],
                   check=True, capture_output=True, env=env, cwd=app_dir)
    for item in src.rglob('*'):
        other = dest/'data'/item.name
        assert other.is_dir() if item.is_dir() else other.read_bytes() == item.read_bytes()
    assert list(app_dir.iterdir()) == [app]
    assert not list(scratch.iterdir()), list(scratch.iterdir())
    print('PASS: standalone EXE, standard token, system PATH, concurrent runs, LZH, cleanup')
