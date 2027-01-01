import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { renderWinget, submitWinget, updateScoop } from './windows-packages.mjs';
import { releaseFiles } from './gitee-release.mjs';

const release = { version: '3.10.0', portableHash: 'a'.repeat(64), setupHash: 'B'.repeat(64) };
const repo = 'https://github.com/javahbp-cpu/panZip';
const installer = 'javahbp-cpu.panZip.installer.yaml';
const files = {};
for (const kind of ['', '.installer', '.locale.zh-CN', '.locale.zh-TW', '.locale.en-US']) {
  files['javahbp-cpu.panZip' + kind + '.yaml'] = 'PackageIdentifier: javahbp-cpu.panZip\nPackageVersion: 3.9.0\n';
}
files[installer] += 'InstallerType: nullsoft\nScope: user\nInstallers:\n- Architecture: x64\n  InstallerUrl: ' +
  repo + '/releases/download/v3.9.0/panZip-3.9.0-x64-Setup.exe\n  InstallerSha256: ' + 'C'.repeat(64) + '\n';
files['javahbp-cpu.panZip.locale.en-US.yaml'] += 'ReleaseNotesUrl: ' + repo + '/releases/tag/v3.9.0\n';

test('Scoop 用免安装版，拒绝同版替换和回退', () => {
  const source = JSON.parse(readFileSync(new URL('../../bucket/panzip.json', import.meta.url)));
  source.version = '3.9.0';
  const next = updateScoop(JSON.stringify(source), release);
  assert.deepEqual(JSON.parse(next).architecture['64bit'], {
    url: repo + '/releases/download/v3.10.0/panZip.exe', hash: release.portableHash
  });
  assert.equal(updateScoop(next, release), next);
  assert.throws(() => updateScoop(next, { ...release, portableHash: 'd'.repeat(64) }), /附件变化/);
  assert.throws(() => updateScoop(next, { version: '3.9.1' }), /回退/);
});

test('后续版本缺少 v3 清单时拒绝发布', () => {
  const assets = ['7z2606-src.tar.xz', 'panZip-3.10.0-x64-Setup.exe', 'panZip.exe', 'panZip.update', 'panZip.v2.update']
    .map(name => ({ name, size: 1, state: 'uploaded', digest: 'sha256:' + 'a'.repeat(64) }));
  assert.throws(() => releaseFiles({ assets }, release.version), /panZip.v3.update/);
});

test('WinGet 只更新已知格式的安装版和三种语言', () => {
  const next = renderWinget(files, '3.9.0', release);
  assert.ok(next[installer].includes('/v3.10.0/panZip-3.10.0-x64-Setup.exe\n  InstallerSha256: ' + release.setupHash));
  for (const text of Object.values(next)) assert.ok(!text.includes('3.9.0'));
  assert.throws(() => renderWinget({ ...files, [installer]: files[installer].replace('user', 'machine') }, '3.9.0', release));
  assert.throws(() => renderWinget({}, '3.9.0', release));
});

test('WinGet 只创建一个分支和 PR，中途失败不覆盖别人已有的提交', () => {
  const state = { prs: [], branches: [], writes: [] };
  const run = () => submitWinget(release, { sha: 'parent', commit: { tree: { sha: 'tree' } } }, files, (path, body) => {
    if (path.includes('/pulls?')) return state.prs;
    if (path.startsWith('search/')) return { incomplete_results: false, total_count: 0 };
    if (path.endsWith('/latest')) return { tag_name: 'v3.10.0' };
    if (path.includes('matching-refs')) return state.branches;
    if (path.endsWith('/commits/other')) return { parents: [], files: [] };
    state.writes.push(path.split('/').at(-1));
    if (body.tree instanceof Array) {
      assert.equal(body.base_tree, 'tree');
      assert.equal(body.tree.length, 5);
      assert.ok(body.tree.every(f => f.path.startsWith('manifests/j/javahbp-cpu/panZip/3.10.0/')));
    }
    if (path.endsWith('/pulls')) {
      assert.equal(body.head, 'javahbp-cpu:panzip-3.10.0');
      state.prs.push({ state: 'open', html_url: 'mock' });
      return state.prs[0];
    }
    return { sha: 'mock' };
  });
  run();
  run();
  state.prs = [];
  state.branches = [{ ref: 'refs/heads/panzip-3.10.0', object: { sha: 'other' } }];
  assert.throws(run, /同名分支/);
  assert.deepEqual(state.writes, ['trees', 'commits', 'refs', 'pulls']);
});
