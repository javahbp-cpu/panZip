import test from 'node:test';
import assert from 'node:assert/strict';
import { render, summarize } from './downloads.mjs';

const asset = (id, name, count = 1) => ({ id, name, download_count: count, size: 4147200 });
const release = { tag_name: 'v3.12.0', draft: false, assets: [
  asset(1, 'panZip.exe', 9), asset(2, 'panZip-3.12.0-x64-Setup.exe', 8),
  asset(3, 'panZip-1.5.1-linux-amd64.deb'), asset(4, 'panZip-1.5.1-linux-loong64.rpm'),
  asset(5, 'panZip-1.5.1-linux-arm64.tar.gz'), asset(6, 'FengZip.exe'),
  asset(7, 'panZip.v3.update', 99), asset(8, '7z2606-src.tar.xz'), asset(9, 'debug.exe'),
  asset(10, 'panZip-source.zip'), asset(11, 'FengZip.update')
] };

test('跨版本统计程序下载，跳过重复页、草稿、清单、源码和其他附件', () => {
  const old = { tag_name: 'v1.1.0', draft: false, assets: [
    asset(12, 'FengZip-1.1-x64.zip'), asset(13, 'FengZip-1.5.0-linux-arm64.deb')
  ] };
  const draft = { ...release, draft: true, assets: [asset(14, 'panZip.exe', 100)] };
  assert.deepEqual(summarize([draft, release, release, old], release.tag_name), { downloads: 23, size: 4147200 });
});

test('首页版本缺失或统计无效时停止生成', () => {
  assert.throws(() => summarize([release], 'v3.11.0'), /免安装版/);
  assert.throws(() => summarize([{ ...release, assets: [asset(15, 'panZip.exe', -1)] }], release.tag_name), /无效/);
});

test('中英文统计一致，下载破千后向下取整，Star 达到 100 后才展示', () => {
  const stats = { downloads: 999, size: 4147200, stars: 99, languages: 10 };
  const zh = render(stats, false);
  assert.match(zh, /999 GitHub 累计下载 · 3.96 MiB 免安装版 · 10 界面语言/);
  assert.doesNotMatch(zh, /GitHub Stars/);
  const en = render({ ...stats, downloads: 1000, stars: 100 }, true);
  assert.match(en, /1,000\+ GitHub downloads · 3.96 MiB Portable EXE · 10 Languages · 100 GitHub Stars/);
  assert.match(render({ ...stats, downloads: 1199 }, false), /1,100\+/);
});
