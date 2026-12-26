"""Windows CLI extraction benchmark. Run from the panZip repository root."""
import argparse
import hashlib
import json
import os
import platform
import random
import statistics
import subprocess
import tempfile
import time
from pathlib import Path

FORMATS = {
    'zip': ['-tzip', '-mm=Deflate'],
    '7z': ['-t7z', '-m0=LZMA2:d=16m', '-ms=on', '-mf=off'],
}


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def manifest(root):
    return {f.relative_to(root).as_posix(): [f.stat().st_size, sha(f)]
            for f in sorted(root.rglob('*')) if f.is_file()}


def generate(root):
    rng = random.Random(170)
    root.mkdir(parents=True)
    # 每个文件混合随机字节、重复块和有规律的记录，避免只测零填充。
    for i in range(256):
        records = ''.join(f'{i:03d},{j:05d},{j % 101:03d},reading\n'
                          for j in range(14000)).encode('ascii')
        data = rng.randbytes(128 * 1024) + rng.randbytes(8192) * 16 + records[:256 * 1024]
        (root / f'{i:03d}.bin').write_bytes(data)


def command(name, exe, archive, output):
    if name in ('panZip', 'panZip previous'):
        return [exe, '--extract', archive, output]
    if name == 'Bandizip':
        return [exe, 'x', '-y', f'-o:{output}', archive]
    if name == 'WinRAR':
        return [exe, 'x', '-y', '-inul', archive, str(output) + os.sep]
    return [exe, 'x', '-y', f'-o{output}', archive]


def timed_run(cmd, work, timeout=180):
    # 隐藏进度窗口，避免 WinRAR 的 -ibck 把进程调到空闲优先级。
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = subprocess.SW_HIDE
    start = time.perf_counter_ns()
    subprocess.run(cmd, cwd=work, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                   check=True, timeout=timeout, startupinfo=startup)
    return round((time.perf_counter_ns() - start) / 1e9, 6)


def measure(cmd, work, output, expected):
    elapsed = timed_run(cmd, work)
    if manifest(output) != expected:
        raise RuntimeError(f'{cmd[0].name} output differs from source')
    return elapsed


def benchmark(work, tools, only=False, rounds=None):
    source = work / 'input'
    generate(source / 'sample')
    expected = manifest(source)
    result = {
        'windows': platform.version(), 'python': platform.python_version(),
        'logical_cpus': os.cpu_count(), 'exe_sha256': {k: sha(v) for k, v in tools.items()},
        'winrar_background': False,
        'file_count': len(expected), 'bytes': sum(v[0] for v in expected.values()),
        'manifest_sha256': hashlib.sha256(json.dumps(expected, sort_keys=True).encode()).hexdigest(),
        'archives': {},
    }
    names = ['panZip'] if only else list(tools)
    formats = FORMATS.copy()
    if 'panZip previous' in tools:
        names = ['panZip previous', 'panZip']
        # 同一份旧版生成独立固实组。固定修改时间，使 7Z 目录也能重现。
        for path in source.rglob('*'):
            os.utime(path, (1700000000, 1700000000))
        formats['groups.7z'] = None
    if only:
        result['packager_sha256'] = result['exe_sha256']['7-Zip']
        result['exe_sha256'] = {k: result['exe_sha256'][k] for k in names}
    for fmt, options in formats.items():
        arc = work / ('sample.' + fmt)
        if options is None:
            subprocess.run([tools['panZip previous'], '--pack', arc, 'sample'],
                           cwd=source, check=True, timeout=300)
        else:
            subprocess.run([tools['7-Zip'], 'a', '-bso0', '-mx5', '-mmt=1', '-mtc=off',
                            '-mtm=off', '-mta=off', *options, arc, 'sample'],
                           cwd=source, check=True, timeout=300)
        samples = {name: [] for name in names}
        info = {'bytes': arc.stat().st_size, 'sha256': sha(arc), 'rounds': []}
        result['archives'][fmt] = info
        # 每个工具预热一次，之后轮换顺序，让各工具在每个位置各跑一次。
        for index in range(-1, rounds or len(names)):
            offset = index % len(names)
            order = names[offset:] + names[:offset]
            row = {'warmup': index == -1, 'order': order, 'seconds': {}}
            for name in order:
                with tempfile.TemporaryDirectory(dir=work) as target:
                    output = Path(target)
                    cmd = command(name, tools[name], arc, output)
                    elapsed = measure(cmd, work, output, expected)
                row['seconds'][name] = elapsed
                if index >= 0:
                    samples[name].append(elapsed)
                print(fmt, index, name, elapsed, 'verified', flush=True)
            info['rounds'].append(row)
        info['median_seconds'] = {k: round(statistics.median(v), 6) for k, v in samples.items()}
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--panzip', type=Path, default=Path('panZip.exe'))
    parser.add_argument('--seven', type=Path, default=Path('build/7zip-26.06/7z.exe'))
    parser.add_argument('--bandizip', type=Path)
    parser.add_argument('--winrar', type=Path)
    parser.add_argument('--panzip-only', action='store_true', help='Use 7-Zip only to create the archives')
    parser.add_argument('--previous', type=Path, help='Compare against an older panZip and include its multi-group 7Z')
    parser.add_argument('--rounds', type=int, help='Timed rounds after warm-up')
    parser.add_argument('--work', type=Path, help='Parent directory for temporary input and output')
    parser.add_argument('--output', type=Path, default=Path('build/benchmark.json'))
    args = parser.parse_args()
    if args.rounds is not None and args.rounds < 1:
        parser.error('--rounds must be positive')
    if args.previous and (not args.panzip_only or args.bandizip or args.winrar):
        parser.error('Use --previous with --panzip-only and no third-party extractors')
    paths = {'panZip': args.panzip, 'Bandizip': args.bandizip,
             '7-Zip': args.seven, 'WinRAR': args.winrar}
    tools = {name: path.resolve(strict=True) for name, path in paths.items() if path}
    if args.previous:
        tools['panZip previous'] = args.previous.resolve(strict=True)
    if args.output.exists():
        parser.error('Choose a new output file')
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=(args.work or args.output.parent).resolve(strict=True)) as tmp:
        report = benchmark(Path(tmp), tools, args.panzip_only, args.rounds)
    args.output.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
