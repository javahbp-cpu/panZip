"""Regenerate the two README charts from the published extraction timings."""
import json
from pathlib import Path
from xml.sax.saxutils import escape

ROOT = Path(__file__).resolve().parent
VERSIONS = {'panZip': '1.8.2', 'Bandizip': '8.03 Beta', '7-Zip': '26.06', 'WinRAR': '7.30'}


def timings(baseline, current, kind=None):
    def read(filename):
        data = json.loads((ROOT / filename).read_text(encoding='utf-8-sig'))
        sample = data['archives'][kind] if kind else data
        digest = sample['sha256'] if kind else data['archive_sha256']
        run = next(r for r in sample['rounds'] if not r.get('warmup'))
        return (digest, data['manifest_sha256']), run['seconds']

    original, seconds = read(baseline)
    updated, latest = read(current)
    if original != updated:
        raise ValueError(f'Archive or output mismatch in {current}')
    seconds['panZip'] = latest['panZip']
    return seconds


def chart(large, zip_times, seven_times, english):
    title = 'Extraction time' if english else '解压用时'
    hint = 'Shorter bars are faster' if english else '用时越短，解压越快'
    files = '10,695 files' if english else '10,695 个文件'
    scale = 'Independent scales' if english else '各组刻度独立'
    svg = [
        '<svg xmlns="http://www.w3.org/2000/svg" width="880" height="482" viewBox="0 0 880 482" role="img" aria-labelledby="title desc">',
        f'<title id="title">{title} · Windows x64</title>',
        f'<desc id="desc">{hint} · {scale}</desc>',
        '<rect width="880" height="482" fill="#fff"/>',
        '<g font-family="Segoe UI, Microsoft YaHei, Arial, sans-serif">',
    ]

    def label(x, y, text, size=16, color='#203348', weight=400, anchor='start'):
        svg.append(f'<text x="{x:g}" y="{y}" font-size="{size}" fill="{color}" '
                   f'font-weight="{weight}" text-anchor="{anchor}">{escape(text)}</text>')

    def line(x1, y1, x2, y2, color='#dbe3ea'):
        svg.append(f'<path d="M{x1:g} {y1} L{x2:g} {y2}" stroke="{color}"/>')

    def plot(times, x, y, step, major, big=False):
        start = x + (178 if big else 84)
        pitch, height, size = (40, 20, 17) if big else (32, 14, 15)
        unit = 's' if big else 'ms'
        for i in range(5):
            tick = start + i * step
            line(tick, y - 17, tick, y + pitch * 3 + 16, '#c2ced8' if not i else '#e8edf1')
            label(tick, y + pitch * 3 + 35, str(i * major), 13, '#536579', anchor='middle')
        for i, (name, version) in enumerate(VERSIONS.items()):
            center = y + pitch * i
            value = times[name] * (1 if big else 1000)
            width = value * step / major
            color = '#0b726c' if i == 0 else '#203348'
            fill = '#0b726c' if i == 0 else '#8196aa'
            label(x, center + 5, name, size, color, 700 if not i else 500)
            if big:
                label(x + 90, center + 5, version, 14, '#536579')
            svg.append(f'<rect x="{start}" y="{center - height // 2}" width="{width:.3f}" '
                       f'height="{height}" rx="2" fill="{fill}"/>')
            number = f'{value:.2f}' if big else f'{value:.0f}'
            label(start + width + 9, center + 5, f'{number} {unit}', size, color, 700 if not i else 600)

    label(26, 39, 'ZIP64 · 20.15 GiB', 22, weight=700)
    label(230, 38, files, 16, '#536579')
    label(854, 38, hint, 16, '#0b726c', 600, 'end')
    plot(large, 26, 82, 136, 50, big=True)
    line(26, 258, 854, 258)
    line(440, 280, 440, 461)
    label(26, 298, 'ZIP · 128 MiB', 19, weight=700)
    label(455, 298, '7Z · 128 MiB', 19, weight=700)
    label(854, 298, scale, 14, '#536579', anchor='end')
    plot(zip_times, 26, 330, 66, 100)
    plot(seven_times, 455, 330, 66, 300)
    svg.extend(['</g>', '</svg>'])
    return '\n'.join(svg) + '\n'


if __name__ == '__main__':
    large = timings('large-original.json', 'large.json')
    small = [timings('results-pre-zip64.json', 'results.json', kind) for kind in ('zip', '7z')]
    for english, filename in [(False, 'benchmark.svg'), (True, 'benchmark-en.svg')]:
        output = ROOT.parent / 'assets' / filename
        output.write_bytes(chart(large, *small, english).encode('utf-8'))
