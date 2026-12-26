"""ZIP creation at each tool's default settings. No private input paths in the report."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import tempfile
import zipfile

from extract import generate, manifest, sha, timed_run


def benchmark(work, tools):
    source = work / 'sample'
    generate(source)
    expected = manifest(work)
    result = dict(windows=platform.version(), logical_cpus=os.cpu_count(),
                  files=len(expected), bytes=sum(v[0] for v in expected.values()),
                  manifest_sha256=hashlib.sha256(json.dumps(expected, sort_keys=True).encode()).hexdigest(),
                  zip={})
    for warmup in (True, False):
        for name, exe in tools.items():
            target = work / 'result.zip'
            if name == 'Bandizip':
                args = ['c', '-fmt:zip']
            elif name == 'WinRAR':
                args = ['a', '-afzip', '-y', '-inul']
            elif name == '7-Zip':
                args = ['a', '-tzip']
            else:
                args = ['--pack']
            elapsed = timed_run([exe, *args, target, 'sample'], work)
            with zipfile.ZipFile(target) as archive:
                entries = [e for e in archive.infolist() if not e.is_dir()]
                actual = {e.filename: [e.file_size, hashlib.sha256(archive.read(e)).hexdigest()]
                          for e in entries}
                if len(entries) != len(expected) or actual != expected:
                    raise ValueError(name + ' ZIP contents differ')
            if not warmup:
                result['zip'][name] = dict(exe_sha256=sha(exe), seconds=elapsed, bytes=target.stat().st_size)
                print(name, elapsed, target.stat().st_size, flush=True)
            target.unlink()
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--panzip', type=Path, default=Path('panZip.exe'))
    parser.add_argument('--previous', type=Path)
    parser.add_argument('--seven', type=Path, default=Path('build/7zip-26.06/7z.exe'))
    parser.add_argument('--bandizip', type=Path)
    parser.add_argument('--winrar', type=Path)
    parser.add_argument('--winrar-only', action='store_true', help='Only measure WinRAR ZIP creation')
    parser.add_argument('--output', type=Path, default=Path('build/pack.json'))
    parser.add_argument('--panzip-only', action='store_true', help='Repeat only panZip using the same sample')
    args = parser.parse_args()
    tools = {'7-Zip': args.seven, 'Bandizip': args.bandizip}
    if args.previous:
        tools['panZip previous'] = args.previous
    tools['panZip'] = args.panzip
    if args.winrar:
        tools['WinRAR'] = args.winrar
    if args.panzip_only:
        if args.winrar_only:
            parser.error('Choose either --panzip-only or --winrar-only')
        tools = {'panZip': args.panzip}
    elif args.winrar_only:
        if not args.winrar:
            parser.error('--winrar-only requires --winrar')
        tools = {'WinRAR': args.winrar}
    elif not args.bandizip:
        parser.error('Supply --bandizip or use --winrar-only')
    if args.output.exists():
        parser.error('Choose a new report file')
    with tempfile.TemporaryDirectory() as tmp:
        result = benchmark(Path(tmp), {name: path.resolve(strict=True) for name, path in tools.items()})
    args.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf8')
