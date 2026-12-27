"""Time from load() to the first readable screen and the complete archive list on Windows."""
import argparse
import hashlib
import json
from pathlib import Path
import statistics
import subprocess
import tempfile
import zipfile


def sample(path, count):
    with zipfile.ZipFile(path, 'x') as z:
        for i in range(count):
            name = f'资料/{i // 1000:04d}/record-{i:06d}.txt'
            z.writestr(zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0)), b'panZip\n')


def benchmark(args):
    if args.output.exists() or not (1 <= args.count <= 524288 and args.rounds > 0):
        raise ValueError('Choose a new report path, 1..524288 entries and at least one round')
    tools = {'old': args.old.resolve(strict=True), 'new': args.new.resolve(strict=True)}
    rounds = {k: [] for k in tools}
    with tempfile.TemporaryDirectory(dir=args.work, prefix='pz-open-') as tmp:
        archive = Path(tmp).resolve()/'records.zip'
        sample(archive, args.count)
        result = dict(archive_sha256=hashlib.sha256(archive.read_bytes()).hexdigest(),
                      probe_sha256={k: hashlib.sha256(v.read_bytes()).hexdigest() for k, v in tools.items()},
                      entries=args.count, rounds=rounds)
        for i in range(args.rounds+1):
            for key in (tools if i % 2 else reversed(tools)):
                cmd = [tools[key], archive, str(args.count)]
                data = subprocess.check_output(cmd, cwd=tmp, timeout=130,
                                               creationflags=subprocess.CREATE_NO_WINDOW)
                record = json.loads(data)
                if record['files'] != args.count or not (0 < record['checked_rows'] <= record['first_count'] <= args.count):
                    raise RuntimeError('Archive listing is incomplete')
                print(i, key, record, flush=True)
                if i:
                    rounds[key].append(record)
    result['median'] = {k: {field: statistics.median(row[field] for row in values)
                            for field in ('ready_ms', 'full_ms')} for k, values in rounds.items()}
    print(result['median'])
    args.output.parent.mkdir(exist_ok=True, parents=True)
    with args.output.open('x', encoding='utf8') as out:
        json.dump(result, out, indent=2)
        out.write('\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ['old', 'new', 'work', 'output']:
        parser.add_argument('--'+name, type=Path, required=True)
    parser.add_argument('--count', type=int, default=200000)
    parser.add_argument('--rounds', type=int, default=6)
    benchmark(parser.parse_args())
