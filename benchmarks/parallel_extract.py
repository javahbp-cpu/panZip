"""Windows: time two panZip extractions, probe the first target volume, verify both trees."""
import argparse
import ctypes as c
from ctypes import wintypes as w
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

from extract import command, manifest
import response


class Counters(c.Structure):
    _fields_ = [(name, c.c_ulonglong) for name in
                ('reads', 'writes', 'other', 'bytes_read', 'bytes_written', 'other_bytes')]


class Limits(c.Structure):
    _fields_ = [('time_limits', c.c_longlong * 2), ('flags', w.DWORD),
                ('working_sets', c.c_size_t * 2), ('processes', w.DWORD),
                ('affinity', c.c_size_t), ('priority', w.DWORD), ('scheduling', w.DWORD),
                ('io', Counters), ('memory_limits', c.c_size_t * 4)]


def run_pair(exe, archive, first, second, stats):
    # 探针超时或被取消时，Windows 会连同本次启动的两个子进程一起回收。
    kernel = response.kernel
    kernel.CreateJobObjectW.restype = w.HANDLE
    job = w.HANDLE(kernel.CreateJobObjectW(None, None))
    limits = Limits(flags=0x2000)  # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
    if not job or not kernel.SetInformationJobObject(job, 9, c.byref(limits), c.sizeof(limits)) \
            or not kernel.AssignProcessToJobObject(job, w.HANDLE(-1)):
        raise c.WinError(c.get_last_error())
    processes, tasks = [], []
    start = time.perf_counter()

    def elapsed():
        return round(time.perf_counter() - start, 6)

    for out in (first, second):
        tasks.append(dict(start_s=elapsed(), first_write_s=None, last_write_s=None))
        processes.append(subprocess.Popen(command('panZip', exe, archive, out), cwd=out,
                                          creationflags=subprocess.CREATE_NO_WINDOW))
    while True:
        for proc, task in zip(processes, tasks):
            if 'end_s' in task:
                continue
            io = Counters()
            if not kernel.GetProcessIoCounters(w.HANDLE(int(proc._handle)), c.byref(io)):
                raise c.WinError(c.get_last_error())
            now = elapsed()
            if io.bytes_written > task.get('written_bytes', 0):
                if task['first_write_s'] is None:
                    task['first_write_s'] = now
                task.update(last_write_s=now, written_bytes=io.bytes_written)
            if proc.poll() is not None:
                if proc.returncode:
                    raise subprocess.CalledProcessError(proc.returncode, proc.args)
                task.update(end_s=now, seconds=round(now-task['start_s'], 6))
        if all('end_s' in x for x in tasks):
            break
        time.sleep(.01)
    ends = max(t['end_s'] for t in tasks)
    overlap = None
    if all(t['first_write_s'] is not None for t in tasks):
        overlap = max(0., min(t['last_write_s'] for t in tasks) - max(t['first_write_s'] for t in tasks))
        overlap = round(overlap, 6)
    stats.write_text(json.dumps(dict(tasks=tasks, seconds=ends, write_span_overlap_s=overlap)), encoding='utf8')


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def benchmark(args):
    exe, archive = args.exe.resolve(strict=True), args.archive.resolve(strict=True)
    work = args.work.resolve(strict=True)
    second = args.second.resolve(strict=True) if args.second else work
    expected = json.loads(args.manifest.read_text(encoding='utf8'))
    size = sum(item[0] for item in expected.values())
    if not size or args.output.exists():
        raise ValueError('Need a nonempty sample and a new output path')
    same_volume = second.drive == work.drive
    for target in (work, second):
        if shutil.disk_usage(target).free < (2 if same_volume else 1)*size + (1 << 30):
            raise RuntimeError('Insufficient free space for both outputs')
    report = dict(exe_sha256=digest(exe), archive_sha256=digest(archive), same_drive_letter=same_volume,
                  manifest_sha256=digest(args.manifest), files_per_task=len(expected), bytes_per_task=size)
    with tempfile.TemporaryDirectory(dir=work, prefix='pz-pair-') as a, \
            tempfile.TemporaryDirectory(dir=second, prefix='pz-pair-') as b:
        one, two, stats = Path(a)/'out', Path(b)/'out', Path(a)/'pair.json'
        one.mkdir()
        two.mkdir()
        cmd = [sys.executable, '-B', Path(__file__).resolve(), '--pair', exe, archive, one, two, stats]
        probe = response.measure(cmd, work, 600)
        # response.py 的进程内存属于 Python 计时器，不能当作解压进程内存。
        for key in ('peak_commit_MiB', 'peak_working_set_MiB'):
            probe['extraction'].pop(key)
        pair = json.loads(stats.read_text(encoding='utf8'))
        pair['combined_MiB_s'] = round(2 * size / response.MiB / pair['seconds'], 2)
        print('pair', pair, flush=True)
        if any(manifest(folder) != expected for folder in (one, two)):
            raise RuntimeError('Extracted outputs differ from the input manifest')
        report.update(pair=pair, first_volume=probe, verified_files=2 * len(expected))
    args.output.parent.mkdir(exist_ok=True, parents=True)
    with args.output.open('x', encoding='utf8') as out:
        json.dump(report, out, indent=2)
        out.write('\n')


if __name__ == '__main__':
    if sys.argv[1:2] == ['--pair']:
        run_pair(*map(Path, sys.argv[2:]))
    else:
        parser = argparse.ArgumentParser(description=__doc__)
        for name in ['exe', 'archive', 'manifest', 'work', 'output']:
            parser.add_argument('--'+name, type=Path, required=True)
        parser.add_argument('--second', type=Path, help='Second target directory, defaults to --work')
        benchmark(parser.parse_args())
