"""Time Windows extraction, check SHA-256 and include the isolated decoder in memory samples."""
import argparse
import ctypes as c
from ctypes import wintypes as w
import json
import os
from pathlib import Path
import platform
import statistics
import subprocess
import tempfile
import time

from extract import command, manifest, sha
from large import digest
from response import Memory, MiB, kernel, memory_info


class Entry(c.Structure):
    _fields_ = [('size', w.DWORD), ('usage', w.DWORD), ('pid', w.DWORD), ('heap', c.c_size_t),
                ('module', w.DWORD), ('threads', w.DWORD), ('parent', w.DWORD), ('priority', c.c_long),
                ('flags', w.DWORD), ('name', c.c_wchar * 260)]


kernel.CreateToolhelp32Snapshot.restype = kernel.OpenProcess.restype = w.HANDLE


def decoder(pid, name):
    snap = c.c_void_p(kernel.CreateToolhelp32Snapshot(2, 0))
    if snap.value == c.c_void_p(-1).value:
        raise c.WinError(c.get_last_error())
    try:
        e = Entry(c.sizeof(Entry))
        more = kernel.Process32FirstW(snap, c.byref(e))
        while more:
            if e.parent == pid and e.name.casefold() == name.casefold():
                return kernel.OpenProcess(0x410, False, e.pid)
            more = kernel.Process32NextW(snap, c.byref(e))
    finally:
        kernel.CloseHandle(snap)


def run(cmd, work, monitor):
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = subprocess.SW_HIDE
    child = None
    peak = 0
    start = time.perf_counter()
    with subprocess.Popen(cmd, cwd=work, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                          startupinfo=startup) as proc:
        try:
            while True:
                status = kernel.WaitForSingleObject(c.c_void_p(int(proc._handle)), 10 if monitor else 1000)
                if status == 0:
                    break
                if status != 258:
                    raise c.WinError(c.get_last_error())
                if time.perf_counter() - start > 300:
                    raise subprocess.TimeoutExpired(cmd, 300)
                if not monitor:
                    continue
                if not child:
                    child = decoder(proc.pid, cmd[0].name)
                total = 0
                for handle in (int(proc._handle), child):
                    mem = Memory(c.sizeof(Memory))
                    if handle and memory_info(c.c_void_p(handle), c.byref(mem), mem.size):
                        total += mem.ws
                peak = max(peak, total)
            rc = proc.wait()
            seconds = round(time.perf_counter() - start, 6)
            if rc:
                raise subprocess.CalledProcessError(rc, cmd)
            return dict(seconds=seconds, sampled_ws_mib=round(peak / MiB, 2) if child else None)
        except BaseException:
            if proc.poll() is None:
                proc.kill()
            raise
        finally:
            if child:
                kernel.CloseHandle(c.c_void_p(child))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('manifest', type=Path)
    parser.add_argument('--work', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--tool', action='append', required=True, help='Label=EXE or 7-Zip/Bandizip/WinRAR=EXE')
    parser.add_argument('--test', action='store_true', help='panZip --test without file output')
    parser.add_argument('--warm', action='store_true')
    parser.add_argument('--rounds', type=int, default=1)
    args = parser.parse_args()
    tools = {}
    for item in args.tool:
        name, _, exe = item.partition('=')
        if not name or not exe or name in tools:
            parser.error('Specify --tool Label=EXE with a unique, nonempty label')
        tools[name] = Path(exe).resolve(strict=True)
    work = args.work.resolve(strict=True)
    archive = args.archive.resolve(strict=True)
    expected = json.loads(args.manifest.read_bytes())
    external = ('7-Zip', 'Bandizip', 'WinRAR')
    if args.output.exists() or args.rounds < 1 or (args.test and any(k in external for k in tools)):
        parser.error('Choose a new output file, a positive round count and supported tools')
    result = dict(windows=platform.version(), python=platform.python_version(), logical_cpus=os.cpu_count(),
                  archive=archive.name, sha256=digest(archive)[0], manifest_sha256=sha(args.manifest),
                  exe_sha256={k: sha(v) for k, v in tools.items()}, test=args.test, warm=args.warm,
                  file_count=len(expected), bytes=sum(x[0] for x in expected.values()), rounds=[])

    def save():
        args.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf8')

    for i in range(-int(args.warm), args.rounds):
        row = {}
        for label in (reversed(tools) if i % 2 else tools):
            with tempfile.TemporaryDirectory(dir=work, prefix='pz-') as tmp:
                out = Path(tmp)
                tool = label if label in external else 'panZip'
                cmd = ([tools[label], '--test', archive] if args.test else
                       command(tool, tools[label], archive, out))
                sample = run(cmd, work, tool == 'panZip')
                if not args.test and manifest(out) != expected:
                    raise ValueError(f'Output differs from SHA-256 manifest for {label}')
                row[label] = sample
                if i >= 0:
                    # Keep verified results if a later tool fails, but exclude incomplete rounds from medians.
                    result['partial'] = row
                    save()
                print(archive.name, i, label, sample, flush=True)
        if i >= 0:
            result['rounds'].append(result.pop('partial'))
            result['median_s'] = {k: statistics.median(r[k]['seconds'] for r in result['rounds']) for k in tools}
            save()
    print(result['median_s'], flush=True)


if __name__ == '__main__':
    main()
