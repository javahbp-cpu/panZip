import { execFileSync } from 'node:child_process';
import { readFileSync, writeFileSync } from 'node:fs';
import { pathToFileURL } from 'node:url';

// 只认正式程序的文件名，保留更名前的发行包。以后新增附件默认不计入。
const windows = /^(?:(?:FengZip|panZip)\.exe|FengZip-1\.1-x64\.zip|panZip-\d+\.\d+\.\d+-x64-Setup\.exe)$/i;
const linux = /^(?:FengZip|panZip)-\d+\.\d+\.\d+-linux-(?:amd64|arm64|loong64)\.(?:deb|rpm|tar\.gz)$/i;

export function summarize(releases, tag) {
  let downloads = 0, size;
  const seen = new Set();
  for (const release of releases) {
    if (release.draft) continue;
    for (const asset of release.assets) {
      const { id, name, download_count: count } = asset;
      if (!windows.test(name) && !linux.test(name)) continue;
      if (!Number.isSafeInteger(id) || !Number.isSafeInteger(count) || count < 0) throw Error('无效的下载数据');
      // 翻页期间如果恰好发版，同一附件可能出现在相邻两页。
      if (seen.has(id)) continue;
      seen.add(id);
      downloads += count;
      if (release.tag_name === tag && name === 'panZip.exe') size = asset.size;
    }
  }
  if (!Number.isSafeInteger(size) || size <= 0) throw Error('未找到首页对应的免安装版');
  return { downloads, size };
}

export function render({ downloads, size, languages, stars }, en) {
  const count = downloads < 1000 ? downloads : (Math.floor(downloads / 100) * 100).toLocaleString('en-US') + '+';
  const items = [
    [count, en ? 'GitHub downloads' : 'GitHub 累计下载'],
    [(size / 1048576).toFixed(2) + ' MiB', en ? 'Portable EXE' : '免安装版'],
    [languages, en ? 'Languages' : '界面语言']
  ];
  if (stars >= 100) items.push([stars.toLocaleString('en-US'), 'GitHub Stars']);
  const w = items.length === 3 ? 156 : 144;
  const width = w * items.length;
  return `<svg xmlns="http://www.w3.org/2000/svg" width="${width}" height="68" viewBox="0 0 ${width} 68">
  <title>${items.map(([value, label]) => value + ' ' + label).join(' · ')}</title>
  <style>
    text { text-anchor: middle; font: 16px "Segoe UI", "Microsoft YaHei", sans-serif; fill: #57606a }
    .value { font-size: 25px; font-weight: 650; fill: #24292f }
    .count { fill: #0b726c }
    path { stroke: #d0d7de }
    @media (prefers-color-scheme: dark) {
      text { fill: #b1bac4 }
      .value { fill: #e6edf3 }
      .count { fill: #58d6c3 }
      path { stroke: #444c56 }
    }
  </style>
${items.map(([value, label], i) => `  <g transform="translate(${w * i},0)">
${i ? '    <path d="M0 12v40"/>\n' : ''}    <text class="value${i ? '' : ' count'}" x="${w / 2}" y="29">${value}</text>
    <text x="${w / 2}" y="53">${label}</text>
  </g>`).join('\n')}
</svg>
`;
}

function main() {
  const repo = 'repos/javahbp-cpu/panZip';
  const api = (...args) => execFileSync('gh', ['api', ...args], { encoding: 'utf8', timeout: 90000, maxBuffer: 16 << 20 });
  const releases = api('--paginate', repo + '/releases?per_page=100', '--jq',
    '.[] | {tag_name,draft,assets:[.assets[] | {id,name,size,download_count}]} | @json').trim().split('\n').map(JSON.parse);
  const stars = JSON.parse(api(repo)).stargazers_count;
  const languages = JSON.parse(readFileSync('src/locale/messages.json')).languages.length;
  const tags = ['README.md', 'README.en.md'].map(file =>
    readFileSync(file, 'utf8').match(/releases\/download\/(v[\d.]+)\/panZip\.exe"/)?.[1]);
  if (!tags[0] || tags[0] !== tags[1]) throw Error('请核对中英文首页的下载版本');
  const stats = { ...summarize(releases, tags[0]), stars, languages };
  console.log(tags[0], stats);
  writeFileSync('assets/downloads.svg', render(stats, false));
  writeFileSync('assets/downloads-en.svg', render(stats, true));
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) main();
