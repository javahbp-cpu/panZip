"""Windows regression for simultaneous CLI extractions and isolated decoder failure."""
import ctypes as c
from ctypes.wintypes import BOOL, DWORD, HANDLE
from hashlib import sha256
import os
from pathlib import Path
import shutil
from subprocess import Popen, PIPE, run
import tempfile
import time
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED

base = Path(__file__).resolve().parents[1]
binary = base / os.environ.get('FENGZIP_TEST_BIN', 'panZip.exe')
mib = 1024 * 1024


class Memory(c.Structure):
    _fields_ = [('size', DWORD), ('faults', DWORD), ('peak', c.c_size_t), ('other', c.c_size_t * 7)]


class ProcessEntry(c.Structure):
    _fields_ = [('size', DWORD), ('usage', DWORD), ('pid', DWORD), ('heap', c.c_size_t),
                ('module', DWORD), ('threads', DWORD), ('parent', DWORD), ('priority', c.c_long),
                ('flags', DWORD), ('name', c.c_wchar * 260)]


kernel = c.WinDLL('kernel32', use_last_error=True)


def api(name, result, *args):
    function = getattr(kernel, name)
    function.argtypes = args
    function.restype = result
    return function


snapshot = api('CreateToolhelp32Snapshot', HANDLE, DWORD, DWORD)
first = api('Process32FirstW', BOOL, HANDLE, c.POINTER(ProcessEntry))
advance = api('Process32NextW', BOOL, HANDLE, c.POINTER(ProcessEntry))
open_process = api('OpenProcess', HANDLE, DWORD, BOOL, DWORD)
image_name = api('QueryFullProcessImageNameW', BOOL, HANDLE, DWORD, c.c_wchar_p, c.POINTER(DWORD))
in_job = api('IsProcessInJob', BOOL, HANDLE, HANDLE, c.POINTER(BOOL))
memory = api('K32GetProcessMemoryInfo', BOOL, HANDLE, c.POINTER(Memory), DWORD)
terminate = api('TerminateProcess', BOOL, HANDLE, DWORD)
close = api('CloseHandle', BOOL, HANDLE)
advapi = c.WinDLL('advapi32', use_last_error=True)
open_token = advapi.OpenProcessToken
open_token.argtypes = HANDLE, DWORD, c.POINTER(HANDLE)
open_token.restype = BOOL
token_info = advapi.GetTokenInformation
token_info.argtypes = HANDLE, DWORD, c.c_void_p, DWORD, c.POINTER(DWORD)
token_info.restype = BOOL


def check_token(process):
    # 直接核对正在做实际解压的工作进程。Job 本身只提供资源和生命周期限制。
    token = HANDLE()
    if not open_token(process, 8, c.byref(token)):  # TOKEN_QUERY
        raise c.WinError(c.get_last_error())
    try:
        for info_class, expected in ((29, 1), (30, 0)):  # TokenIsAppContainer, TokenCapabilities.GroupCount
            data = (DWORD * 16)()
            size = DWORD()
            if not token_info(token, info_class, data, c.sizeof(data), c.byref(size)):
                raise c.WinError(c.get_last_error())
            assert size.value >= 4 and data[0] == expected, (info_class, data[0])
    finally:
        close(token)


def worker(parent, app, interrupt):
    # 仅打开本次 CLI 的直接子进程。独立测试副本、路径、Job 均匹配后保留句柄，
    # 后续不再通过 PID 查找或结束进程，防止 PID 复用。
    listing = snapshot(2, 0)  # TH32CS_SNAPPROCESS
    if listing == HANDLE(-1).value:
        raise c.WinError(c.get_last_error())
    try:
        entry = ProcessEntry(size=c.sizeof(ProcessEntry))
        valid = first(listing, c.byref(entry))
        while valid:
            if entry.parent == parent.pid and entry.name.lower() == app.name.lower():
                handle = open_process(0x410 | int(interrupt), False, entry.pid)
                if handle:
                    size = DWORD(32768)
                    path = c.create_unicode_buffer(size.value)
                    job = BOOL()
                    if (image_name(handle, 0, path, c.byref(size)) and Path(path.value) == app
                            and in_job(handle, None, c.byref(job)) and job and parent.poll() is None):
                        return handle
                    close(handle)
            valid = advance(listing, c.byref(entry))
    finally:
        close(listing)


def peak(handle):
    info = Memory()
    if memory(handle, c.byref(info), c.sizeof(info)):
        return info.peak
    return 0  # 可能恰好退出，保留上一次读到的峰值。


def extract(app, archive, root, expected, interrupt=False):
    children, workers = {}, {}
    cli_peak, worker_peak = {}, {}
    stopped = False
    try:
        for n in ([1] if interrupt else [1, 4]):
            children[n] = Popen([app, f'--threads={n}', '--extract', archive, root/str(n)],
                                stdout=PIPE, stderr=PIPE)
            cli_peak[n] = worker_peak[n] = 0
        deadline = time.monotonic() + 90
        while any(p.poll() is None for p in children.values()):
            if time.monotonic() >= deadline:
                raise TimeoutError('Extraction did not finish')
            for n, proc in children.items():
                if proc.poll() is not None:
                    continue
                cli_peak[n] = max(cli_peak[n], peak(int(proc._handle)))
                if not workers.get(n):
                    workers[n] = worker(proc, app, interrupt)
                if workers[n]:
                    if not worker_peak[n]:
                        check_token(workers[n])
                    worker_peak[n] = max(worker_peak[n], peak(workers[n]))
                    if interrupt and not stopped and any((root/str(n)).glob('.fz-*/资料/*.bin')):
                        if not terminate(workers[n], 242):
                            raise c.WinError(c.get_last_error())
                        stopped = True
            time.sleep(.005)
        for n, proc in children.items():
            _, error = proc.communicate(timeout=10)
            out = root/str(n)
            assert proc.returncode == int(interrupt), (n, proc.returncode, error.decode('utf-16le', 'replace'))
            assert 0 < cli_peak[n] < 256*mib, (n, cli_peak[n])
            assert 0 < worker_peak[n] < 256*mib, (n, 'decoder Job or memory check failed', worker_peak[n])
            if interrupt:
                assert stopped and list(out.iterdir()) == [out/'keep.txt']
                assert (out/'keep.txt').read_bytes() == b'keep'
                print('Decoder interruption, no partial publication, stage cleanup PASS')
            else:
                result = {p.relative_to(out).as_posix(): sha256(p.read_bytes()).digest()
                          for p in out.rglob('*') if p.is_file()}
                assert result == expected and not list(out.glob('.fz-*')), n
                print(f'ZIP threads={n}, peak working sets CLI {cli_peak[n]/mib:.1f} MiB, '
                      f'decoder {worker_peak[n]/mib:.1f} MiB, AppContainer, zero capabilities, Job and SHA-256 PASS')
    finally:
        for handle in workers.values():
            if handle:
                close(handle)
        for proc in children.values():
            if proc.poll() is None:
                proc.kill()
            proc.wait(timeout=10)


with tempfile.TemporaryDirectory(dir=base/'build') as tmp:
    folder = Path(tmp)
    exe = folder/'panZip.exe'
    shutil.copyfile(binary, exe)
    sample = folder/'样本.zip'
    hashes = {}
    with ZipFile(sample, 'w') as z:
        for i in range(2048):
            name = f'资料/{i}.bin'
            data = bytes([i % 251]) * (24 * 1024 + i)
            z.writestr(name, data, ZIP_DEFLATED if i % 4 else ZIP_STORED)
            hashes[name] = sha256(data).digest()
    source_hash = sha256(sample.read_bytes()).digest()
    # 只改变子进程的环境。无法初始化容器时不得走主进程或无限制的兼容解码。
    missing = {k: v for k, v in os.environ.items() if k.upper() != 'LOCALAPPDATA'}
    denied = folder/'no-container'
    denied.mkdir()
    (denied/'keep.txt').write_bytes(b'keep')
    # 现代 Windows 即使按旧版兼容设置启动，容器失败也不能进入无沙箱模式。
    for env in (missing, dict(missing, __COMPAT_LAYER='WIN7RTM')):
        for args in (['--extract', sample, denied], ['--test', sample]):
            refused = run([exe, *args], env=env, capture_output=True, timeout=30)
            message = refused.stderr.decode('utf-16le', 'replace')
            assert refused.returncode == 1 and '解码沙箱' in message and '兼容模式' not in message, (refused.returncode, message)
    assert list(denied.iterdir()) == [denied/'keep.txt'] and (denied/'keep.txt').read_bytes() == b'keep'
    print('Sandbox unavailable, extraction and test fail closed, no files published PASS')
    extract(exe, sample, folder, hashes)
    target = folder/'interrupted'/'1'
    target.mkdir(parents=True)
    (target/'keep.txt').write_bytes(b'keep')
    extract(exe, sample, target.parent, hashes, interrupt=True)
    assert sha256(sample.read_bytes()).digest() == source_hash
