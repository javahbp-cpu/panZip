"""Build both README charts from the measured release and the original comparison runs."""
import json
import re
from pathlib import Path
from xml.sax.saxutils import escape

ROOT = Path(__file__).resolve().parent
REPORT = (ROOT.parent / '功能对照与实测.txt').read_text(encoding='utf8')
VERSION = re.search(r'Windows 版 panZip ([\d.]+)，单次计时', REPORT)[1]
VERSIONS = {'panZip': VERSION, 'Bandizip': '8.03 Beta', '7-Zip': '26.06', 'WinRAR': '7.30'}


def read(filename):
    return json.loads((ROOT / filename).read_text(encoding='utf-8-sig'))


def timings(baseline, current, kind=None):
    def run(data):
        sample = data['archives'][kind] if kind else data
        digest = sample['sha256'] if kind else data['archive_sha256']
        trial = next(r for r in sample['rounds'] if not r.get('warmup'))
        return (digest, data['manifest_sha256']), trial['seconds']

    original, seconds = run(read(baseline))
    updated, latest = run(current)
    if original != updated:
        raise ValueError(f'Archive or output differs from {baseline}')
    seconds['panZip'] = latest['panZip']
    return seconds


def results():
    large = read(f'large-{VERSION}-release.json')
    small = read(f'results-{VERSION}-release.json')
    pack = read(f'pack-{VERSION}.json')
    baseline = read('pack-2.1.0.json')
    winrar = read('pack-winrar-7.30.json')
    release_hash = re.search(r'测速程序 SHA-256\s+([0-9a-fA-F]{64})', REPORT)[1].lower()
    if {large['exe_sha256']['panZip'], small['exe_sha256']['panZip'],
            pack['zip']['panZip']['exe_sha256']} != {release_hash}:
        raise ValueError('Report does not match the published EXE')
    latency = read(f'responsiveness-{VERSION}.json')
    if (latency['exe_sha256'] != release_hash or latency['archive_sha256'] != large['archive_sha256']
            or latency['manifest_sha256'] != large['manifest_sha256']
            or latency['extraction']['seconds'] != large['rounds'][0]['seconds']['panZip']):
        raise ValueError('Disk latency and ZIP64 extraction must come from the same run')
    if not (pack['manifest_sha256'] == baseline['manifest_sha256'] == small['manifest_sha256'] == winrar['manifest_sha256']):
        raise ValueError('Small input differs between runs')
    creation = {name: baseline['zip'][name]['seconds'] for name in ('Bandizip', '7-Zip')}
    if winrar['zip']['WinRAR']['exe_sha256'] != read('results-pre-zip64.json')['exe_sha256']['WinRAR']:
        raise ValueError('WinRAR binary differs between runs')
    creation['WinRAR'] = winrar['zip']['WinRAR']['seconds']
    creation['panZip'] = pack['zip']['panZip']['seconds']
    return (timings('large-original.json', large), creation,
            timings('results-pre-zip64.json', small, 'zip'),
            timings('results-pre-zip64.json', small, '7z'))


def chart(large, creation, zip_times, seven_times, english):
    title = 'Extract 20.15 GiB ZIP64' if english else '解压 20.15 GiB ZIP64'
    subtitle = '10,695 files' if english else '10,695 个文件'
    columns = ('Create ZIP', 'Extract ZIP', 'Extract 7Z') if english else ('创建 ZIP', '解压 ZIP', '解压 7Z')
    accent, ink, muted = '#096c65', '#192f43', '#526678'
    svg = [
        '<svg xmlns="http://www.w3.org/2000/svg" width="720" height="538" viewBox="0 0 720 538" role="img" aria-labelledby="title desc">',
        f'<title id="title">{title} · panZip {VERSION}</title>',
        '<desc id="desc">' + ('Lower times are faster.' if english else '用时越短越快。') + '</desc>',
        '<rect width="720" height="538" fill="#fff"/>',
        '<g font-family="Segoe UI, Microsoft YaHei, Arial, sans-serif" style="font-variant-numeric:tabular-nums">',
    ]

    def label(x, y, text, size=20, color=ink, weight=400, anchor='start'):
        svg.append(f'<text x="{x}" y="{y}" font-size="{size}" fill="{color}" '
                   f'font-weight="{weight}" text-anchor="{anchor}">{escape(text)}</text>')

    def rule(y):
        svg.append(f'<path d="M24 {y} H696" stroke="#dce4ea"/>')

    label(24, 42, title, 25, weight=700)
    label(696, 41, subtitle, 19, muted, anchor='end')
    for i, (name, version) in enumerate(VERSIONS.items()):
        y = 91 + 44 * i
        color, weight = (accent, 700) if not i else (ink, 500)
        label(24, y, name, 20, color, weight)
        label(122, y, version, 17, muted)
        length = 349 * large[name] / max(large.values())
        fill = accent if not i else '#8a9eb1'
        svg.append(f'<rect x="222" y="{y - 15}" width="{length:.2f}" height="16" rx="3" fill="{fill}"/>')
        label(696, y, f'{large[name]:.2f} s', 21, color, weight, 'end')

    rule(258)
    label(24, 304, '128 MiB', 25, weight=700)
    label(696, 303, '256 files' if english else '256 个文件', 19, muted, anchor='end')
    positions = (345, 521, 696)
    for x, column in zip(positions, columns):
        label(x, 351, column, 19, muted, 600, 'end')
    rule(365)
    for i, name in enumerate(VERSIONS):
        y = 399 + 39 * i
        color, weight = (accent, 700) if not i else (ink, 500)
        label(24, y, name, 20, color, weight)
        for x, values in zip(positions, (creation, zip_times, seven_times)):
            number = f'{values[name] * 1000:.0f} ms'
            label(x, y, number, 20, color, weight, 'end')
    svg.extend(['</g>', '</svg>'])
    return '\n'.join(svg) + '\n'


if __name__ == '__main__':
    measurements = results()
    for english, filename in [(False, 'benchmark.svg'), (True, 'benchmark-en.svg')]:
        output = ROOT.parent / 'assets' / filename
        output.write_bytes(chart(*measurements, english).encode('utf-8'))
