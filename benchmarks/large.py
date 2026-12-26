"""Compare extraction of a local, trusted ZIP without publishing its file names."""
import argparse
import hashlib
import json
import os
import platform
import shutil
import statistics
import tempfile
import zipfile
import zlib
from pathlib import Path

from extract import command, sha, timed_run


def digest(path, crc=False):
    h, checksum = hashlib.sha256(), 0
    with path.open('rb') as f:
        while data := f.read(2 << 20):
            h.update(data)
            if crc:
                checksum = zlib.crc32(data, checksum)
    return h.hexdigest(), checksum


def verify(root, files, dirs):
    paths = {p.relative_to(root).as_posix(): p for p in root.rglob('*')}
    if set(paths) != set(files) | dirs or any(not paths[k].is_dir() for k in dirs):
        raise ValueError('Unexpected output paths')
    h = hashlib.sha256()
    for k in sorted(files):
        p = paths[k]
        if not p.is_file() or p.stat().st_size != files[k].file_size:
            raise ValueError('Unexpected file size')
        content, crc = digest(p, True)
        if crc != files[k].CRC:
            raise ValueError('CRC mismatch')
        h.update(json.dumps([k, files[k].file_size, content]).encode() + b'\n')
    return h.hexdigest()


def benchmark(archive, work, tools, report, reverse=False, responsiveness=None):
    with zipfile.ZipFile(archive) as z:
        files, dirs, seen = {}, set(), set()
        for entry in z.infolist():
            name = entry.filename.rstrip('/')
            parts = name.split('/')
            if (any(x in ('', '.', '..') or x.endswith(('.', ' ')) for x in parts)
                    or ':' in name or '\\' in name or name.casefold() in seen
                    or entry.flag_bits & 1 or entry.external_attr & 0x400
                    or (entry.external_attr >> 16) & 0o170000 not in (0, 0o100000, 0o040000)):
                raise ValueError('Expected a ZIP with plain, unique, relative paths')
            seen.add(name.casefold())
            for i in range(1, len(parts)):
                dirs.add('/'.join(parts[:i]))
            if entry.is_dir():
                dirs.add(name)
            else:
                files[name] = entry
    total = sum(x.file_size for x in files.values())
    if not files or dirs.intersection(files) or shutil.disk_usage(work).free < total + (2 << 30):
        raise ValueError('Check ZIP contents or available space')
    info = {'windows': platform.version(), 'python': platform.python_version(),
            'logical_cpus': os.cpu_count(), 'exe_sha256': {k: sha(v) for k, v in tools.items()},
            'archive_bytes': archive.stat().st_size, 'archive_sha256': digest(archive)[0],
            'file_count': len(files), 'directories': len(dirs), 'bytes': total, 'rounds': []}
    print('Archive hashed, starting runs', flush=True)
    orders = [list(tools)]
    if reverse:
        orders.append(list(reversed(tools)))
    for order in orders:
        row = {'order': order, 'seconds': {}}
        info['rounds'].append(row)
        for name in order:
            with tempfile.TemporaryDirectory(dir=work, prefix='pz-') as folder:
                target = Path(folder).resolve()
                if target.parent != work or not target.name.startswith('pz-'):
                    raise ValueError('Unexpected temporary directory')
                cmd = command(name, tools[name], archive, target)
                if responsiveness:
                    from response import measure
                    samples = measure(cmd, work, 1200)
                    seconds = samples['extraction']['seconds']
                else:
                    seconds = timed_run(cmd, work, 1200)
                print(name, seconds, 'checking files', flush=True)
                result = verify(target, files, dirs)
                if result != info.setdefault('manifest_sha256', result):
                    raise ValueError('Output differs between tools')
                row['seconds'][name] = seconds
            report.write_text(json.dumps(info, indent=2) + '\n', encoding='utf8')
            print(name, 'verified and cleaned', flush=True)
    info['median_seconds'] = {k: round(statistics.median(row['seconds'][k]
                              for row in info['rounds']), 6) for k in tools}
    report.write_text(json.dumps(info, indent=2) + '\n', encoding='utf8')
    if responsiveness:
        samples.update(archive_sha256=info['archive_sha256'], exe_sha256=info['exe_sha256']['panZip'],
                       manifest_sha256=info['manifest_sha256'])
        responsiveness.write_text(json.dumps(samples, indent=2) + '\n', encoding='utf8')
    print(info['median_seconds'])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('--panzip', type=Path, default=Path('panZip.exe'))
    parser.add_argument('--seven', type=Path, default=Path('build/7zip-26.06/7z.exe'))
    parser.add_argument('--bandizip', type=Path)
    parser.add_argument('--winrar', type=Path)
    parser.add_argument('--reverse-pass', action='store_true', help='Add a second pass in reverse order')
    parser.add_argument('--panzip-only', action='store_true', help='Repeat just panZip after a code change')
    parser.add_argument('--work', type=Path, default=Path(tempfile.gettempdir()))
    parser.add_argument('--output', type=Path, default=Path('build/large.json'))
    parser.add_argument('--responsiveness', type=Path,
                        help='Write read latency and peak memory for one panZip run on a local Windows drive')
    args = parser.parse_args()
    if args.responsiveness:
        if not args.panzip_only or args.reverse_pass:
            parser.error('--responsiveness requires a single --panzip-only run')
        if args.responsiveness.exists() or args.responsiveness.resolve() == args.output.resolve():
            parser.error('Choose a separate new file for the latency report')
        args.responsiveness.parent.mkdir(exist_ok=True, parents=True)
    paths = {'7-Zip': args.seven, 'panZip': args.panzip,
             'Bandizip': args.bandizip, 'WinRAR': args.winrar}
    if args.panzip_only:
        paths = {'panZip': args.panzip}
    elif not args.bandizip or not args.winrar:
        parser.error('Supply --bandizip and --winrar for the four-tool comparison')
    if args.output.exists():
        parser.error('Choose a new report file')
    args.output.parent.mkdir(exist_ok=True, parents=True)
    benchmark(args.archive.resolve(strict=True), args.work.resolve(strict=True),
              {k: v.resolve(strict=True) for k, v in paths.items()}, args.output, args.reverse_pass,
              args.responsiveness)
