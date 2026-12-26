"""Optional Windows latency probe for a single extraction, never reads archive contents."""
import ctypes as c
from ctypes import wintypes as w
import math
import os
from pathlib import Path
import statistics
import subprocess
import tempfile
import threading
from time import perf_counter

kernel = c.WinDLL('kernel32', use_last_error=True)
kernel.CreateFileW.restype = kernel.VirtualAlloc.restype = c.c_void_p
memory_info = c.WinDLL('psapi', use_last_error=True).GetProcessMemoryInfo
MiB = 1 << 20


class Disk(c.Structure):
    _fields_ = [(key, c.c_longlong) for key in ('read', 'written', 'read_time', 'write_time', 'idle')]
    _fields_ += [(key, w.DWORD) for key in ('reads', 'writes', 'queue', 'splits')]
    _fields_ += [('time', c.c_longlong), ('number', w.DWORD), ('manager', w.WCHAR * 8)]


class Memory(c.Structure):
    _fields_ = [('size', w.DWORD), ('faults', w.DWORD)]
    _fields_ += [(key, c.c_size_t) for key in ('peak_ws', 'ws', 'peak_paged', 'paged',
                                               'peak_nonpaged', 'nonpaged', 'commit', 'peak_commit')]


def snapshot(volume):
    disk, count = Disk(), w.DWORD()
    if not kernel.DeviceIoControl(volume, 0x70020, None, 0, c.byref(disk), c.sizeof(disk),
                                  c.byref(count), None) or count.value < c.sizeof(disk):
        raise c.WinError(c.get_last_error())
    return disk


def summary(times):
    values = sorted(times)
    if not values:
        raise RuntimeError('No probe samples')
    return dict(n=len(values), median_ms=round(statistics.median(values), 3),
                p95_ms=round(values[math.ceil(len(values)*.95)-1], 3),
                p99_ms=round(values[math.ceil(len(values)*.99)-1], 3),
                max_ms=round(values[-1], 3), over100ms=sum(v > 100 for v in values))


def sample(handle, buffer, volume, work, seconds, cmd=None):
    stop = threading.Event()
    reads, late, errors = [], [], []

    def probe():
        count = w.DWORD()
        try:
            while not stop.is_set():
                offset = c.c_longlong(4096 * ((len(reads)*701) % 2048))
                start = perf_counter()
                if (not kernel.SetFilePointerEx(handle, offset, None, 0)
                        or not kernel.ReadFile(handle, buffer, 4096, c.byref(count), None)
                        or count.value != 4096):
                    raise c.WinError(c.get_last_error())
                elapsed = perf_counter() - start
                reads.append(1000 * elapsed)
                stop.wait(max(.001, .1 - elapsed))
        except Exception as error:
            errors.append(error)
            stop.set()

    proc = None
    thread = threading.Thread(target=probe)
    before = snapshot(volume)
    thread.start()
    try:
        start = perf_counter()
        if cmd:
            proc = subprocess.Popen(cmd, cwd=work, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                                    creationflags=subprocess.CREATE_NO_WINDOW)
        handle_wait = c.c_void_p(int(proc._handle) if proc else -1)
        log_at = 20
        while True:
            tick = perf_counter()
            result = kernel.WaitForSingleObject(handle_wait, 20)
            now = perf_counter()
            if result == 0:
                break
            if result != 258:
                raise c.WinError(c.get_last_error())
            late.append(max(0., (now - tick - .02) * 1000))
            if errors:
                raise errors[0]
            if now - start >= seconds:
                if proc:
                    raise subprocess.TimeoutExpired(cmd, seconds)
                break
            if proc and now - start >= log_at:
                disk = snapshot(volume)
                print('Elapsed', log_at, 's, volume written', (disk.written - before.written)//MiB,
                      'MiB, read4k', summary(reads), flush=True)
                log_at += 20
        stop.set()
        after = snapshot(volume)
        report = dict(seconds=round(now-start, 6), writtenMiB=round((after.written-before.written)/MiB, 2),
                      queue=after.queue, idlePercent=round(100*(after.idle-before.idle)/max(1, after.time-before.time), 2))
        if proc:
            if proc.wait():
                raise subprocess.CalledProcessError(proc.returncode, cmd)
            mem = Memory(c.sizeof(Memory))
            if not memory_info(handle_wait, c.byref(mem), mem.size):
                raise c.WinError(c.get_last_error())
            report.update(peak_commit_MiB=round(mem.peak_commit/MiB, 2), peak_working_set_MiB=round(mem.peak_ws/MiB, 2))
    finally:
        stop.set()
        if proc and proc.poll() is None:
            proc.kill()
            proc.wait()
        thread.join()
    if errors:
        raise errors[0]
    report['read4k'] = summary(reads)
    # A synchronous read can span several probe intervals. Count it once and
    # keep its excess time as well, without manufacturing missing samples.
    report['read4k']['over100ms_per_minute'] = round(report['read4k']['over100ms'] * 60 / report['seconds'], 2)
    report['read4k']['excess_over100ms_ms'] = round(sum(max(0, value - 100) for value in reads), 3)
    if late:
        report['wake20ms_delay'] = summary(late)
    return report


def measure(cmd, work, timeout):
    with tempfile.TemporaryDirectory(dir=work, prefix='pz-probe-') as folder:
        file = Path(folder)/'probe.dat'
        with file.open('xb') as output:
            output.write(os.urandom(8*MiB))
            output.flush()
            os.fsync(output.fileno())
        handle = volume = buffer = None
        invalid = c.c_void_p(-1).value
        try:
            handle = c.c_void_p(kernel.CreateFileW(str(file), 0x80000000, 1, None, 3, 0x20000000, None))
            if handle.value == invalid:
                raise c.WinError(c.get_last_error())
            volume = c.c_void_p(kernel.CreateFileW('\\\\.\\' + work.drive, 0, 3, None, 3, 0, None))
            if volume.value == invalid:
                raise c.WinError(c.get_last_error())
            buffer = c.c_void_p(kernel.VirtualAlloc(None, 4096, 0x3000, 4))
            if not buffer:
                raise c.WinError(c.get_last_error())
            result = {}
            for name in ('baseline', 'extraction', 'after10s', 'after20s'):
                active = name == 'extraction'
                data = sample(handle, buffer, volume, work, timeout if active else 10, cmd if active else None)
                print(name, data, flush=True)
                if name == 'baseline' and data['idlePercent'] < 75:
                    raise RuntimeError('The target drive is busy. Retry the benchmark when it is idle.')
                result[name] = data
            return result
        finally:
            if buffer:
                kernel.VirtualFree(buffer, 0, 0x8000)
            for item in (volume, handle):
                if item and item.value != invalid:
                    kernel.CloseHandle(item)
