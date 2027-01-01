// 仓库和下载路径固定。只用 gh 的既有登录或工作流提供的令牌，不读取本机凭据。
import { execFileSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { appendFileSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { pathToFileURL } from 'node:url';
import { releaseFiles, verifyUpdates } from './gitee-release.mjs';

const repo = 'repos/javahbp-cpu/panZip';
const github = 'https://github.com/javahbp-cpu/panZip';
const upstream = 'repos/microsoft/winget-pkgs';
const fork = 'repos/javahbp-cpu/winget-pkgs';
const root = 'manifests/j/javahbp-cpu/panZip';
const id = 'javahbp-cpu.panZip';
const semver = /^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)$/;
const compare = (a, b) => a.localeCompare(b, 'en', { numeric: true });
const hash = data => createHash('sha256').update(data).digest('hex');
const decode = file => Buffer.from(file.content, 'base64').toString();
const check = (ok, message) => { if (!ok) throw new Error(message); };

function gh(args, input) {
  return execFileSync('gh', ['api', ...args], { input, maxBuffer: 105 << 20, timeout: 120000, windowsHide: true });
}
function api(path, body, method = 'POST') {
  const bytes = body ? gh([path, '-X', method, '--input', '-'], JSON.stringify(body)) : gh([path]);
  return JSON.parse(bytes);
}

export function verifiedRelease(tag) {
  const release = api(repo + '/releases/latest');
  const version = release.tag_name.slice(1);
  check(semver.test(version) && release.tag_name === 'v' + version && (!tag || tag === release.tag_name) &&
    release.draft === false && release.prerelease === false, '只处理最新正式版');
  const files = new Map();
  const setup = 'panZip-' + version + '-x64-Setup.exe';
  for (const asset of releaseFiles(release, version)) {
    if (asset.name.endsWith('.xz')) continue;
    check(Number.isSafeInteger(asset.id), '无效附件编号');
    const data = gh(['-H', 'Accept: application/octet-stream', repo + '/releases/assets/' + asset.id]);
    check(data.length === asset.size && 'sha256:' + hash(data) === asset.digest, '附件不匹配 ' + asset.name);
    files.set(asset.name, data);
  }
  verifyUpdates(files, version);
  console.log('Verified release v' + version);
  return { version, setupHash: hash(files.get(setup)).toUpperCase(), portableHash: hash(files.get('panZip.exe')) };
}

export function updateScoop(current, { version, portableHash }) {
  const manifest = JSON.parse(current);
  check(semver.test(manifest.version) && compare(version, manifest.version) >= 0, '禁止回退 Scoop');
  const x64 = manifest.architecture['64bit'];
  const url = github + '/releases/download/v' + version + '/panZip.exe';
  if (manifest.version === version) {
    check(x64.hash === portableHash && x64.url === url, 'Scoop 同版本附件变化，请人工核对');
    return current;
  }
  manifest.version = version;
  Object.assign(x64, { url, hash: portableHash });
  return JSON.stringify(manifest, null, 4) + '\n';
}

function scoop(release, publish) {
  const path = repo + '/contents/bucket/panzip.json';
  const file = api(path + '?ref=main');
  const current = decode(file);
  const next = updateScoop(current, release);
  if (current === next) return console.log('Scoop is current');
  if (!publish) return console.log(next);
  check(api(repo + '/releases/latest').tag_name === 'v' + release.version, '已有更新版本');
  api(path, { branch: 'main', sha: file.sha, message: '同步 Scoop 清单至 ' + release.version,
    content: Buffer.from(next).toString('base64') }, 'PUT');
  check(decode(api(path + '?ref=main')) === next, 'Scoop 远端内容不一致');
}

// 继承微软已收录的多语言清单。若安装方式或字段结构变化，停止并人工核对。
export function renderWinget(files, old, { version, setupHash }) {
  check(semver.test(old) && semver.test(version) && /^[A-F0-9]{64}$/.test(setupHash), '版本或摘要无效');
  const result = {};
  const setup = v => github + '/releases/download/v' + v + '/panZip-' + v + '-x64-Setup.exe';
  for (const [name, text] of Object.entries(files)) {
    check(/^javahbp-cpu\.panZip(?:\.installer|\.locale\.[a-zA-Z-]+)?\.yaml$/.test(name) &&
      text.includes('PackageIdentifier: ' + id + '\n') && text.includes('PackageVersion: ' + old + '\n'), '清单结构变化');
    let next = text.replace('PackageVersion: ' + old + '\n', 'PackageVersion: ' + version + '\n')
      .replace(github + '/releases/tag/v' + old + '\n', github + '/releases/tag/v' + version + '\n');
    if (name === id + '.installer.yaml') {
      check(next.includes('InstallerType: nullsoft\n') && next.includes('Scope: user\n') &&
        next.includes('Architecture: x64\n') && next.includes('InstallerUrl: ' + setup(old) + '\n') &&
        next.match(/InstallerUrl:/g)?.length === 1 && next.match(/InstallerSha256:/g)?.length === 1 &&
        /InstallerSha256: [0-9a-f]{64}\n/i.test(next), '安装包结构变化');
      next = next.replace(setup(old), setup(version)).replace(/InstallerSha256: [0-9a-f]{64}/i, 'InstallerSha256: ' + setupHash);
    }
    result[name] = next;
  }
  for (const suffix of ['', '.installer', '.locale.en-US', '.locale.zh-CN', '.locale.zh-TW'])
    check(result[id + suffix + '.yaml'], '缺少 WinGet 文件 ' + suffix);
  return result;
}

function validate(files) {
  if (process.platform !== 'win32') return;
  const dir = mkdtempSync(join(tmpdir(), 'panzip-winget-'));
  try {
    for (const [name, data] of Object.entries(files)) writeFileSync(join(dir, name), data);
    execFileSync('winget.exe', ['validate', '--manifest', dir], { stdio: 'inherit', windowsHide: true });
  } finally { rmSync(dir, { recursive: true }); }
}

function readManifests(repository, ref, version) {
  const folder = repository + '/contents/' + root + '/' + version;
  const files = {};
  for (const { name } of api(folder + '?ref=' + ref)) {
    check(/^[\w.-]+\.yaml$/.test(name), '未知清单文件');
    files[name] = decode(api(folder + '/' + name + '?ref=' + ref)).replaceAll('\r\n', '\n');
  }
  return files;
}

export function submitWinget({ version, setupHash }, base, files, request = api) {
  const branch = 'panzip-' + version;
  const head = 'javahbp-cpu:' + branch;
  const prs = request(upstream + '/pulls?state=all&head=' + head);
  if (prs.length) {
    check(prs[0].state === 'open' || prs[0].merged_at, '同一版本的 PR 已关闭，请核对');
    return console.log('Existing PR ' + prs[0].html_url);
  }
  const query = 'repo:microsoft/winget-pkgs is:pr is:open in:title "' + id + '" "' + version + '"';
  const found = request('search/issues?q=' + encodeURIComponent(query));
  check(found.incomplete_results === false && found.total_count === 0, '可能有同版本 PR，请先核对');
  check(request(repo + '/releases/latest').tag_name === 'v' + version, '已有更新版本');
  const prefix = root + '/' + version + '/';
  const title = 'New version: ' + id + ' version ' + version;
  const existing = request(fork + '/git/matching-refs/heads/' + branch).find(r => r.ref === 'refs/heads/' + branch);
  if (existing) {
    // 上次可能在创建分支后中断。只接续文件完全一致的分支，不强推。
    const commit = request(fork + '/commits/' + existing.object.sha);
    check(commit.parents.length === 1 && commit.files.length === Object.keys(files).length &&
      commit.files.every(f => f.status === 'added' && f.filename.startsWith(prefix) &&
        files[f.filename.slice(prefix.length)] && f.sha === blob(files[f.filename.slice(prefix.length)])),
      '同名分支已有不同内容');
  } else {
    const tree = Object.entries(files).map(([name, content]) =>
      ({ path: prefix + name, mode: '100644', type: 'blob', content }));
    const added = request(fork + '/git/trees', { base_tree: base.commit.tree.sha, tree });
    const commit = request(fork + '/git/commits', { message: title, tree: added.sha, parents: [base.sha] });
    request(fork + '/git/refs', { ref: 'refs/heads/' + branch, sha: commit.sha });
  }
  const pr = request(upstream + '/pulls', { title, head, base: 'master',
    body: 'Update [panZip ' + version + '](' + github + '/releases/tag/v' + version +
      ') for Windows x64. Per-user NSIS installer.\n\nVerified installer SHA-256: ' + setupHash });
  console.log(pr.html_url);
}

function blob(text) {
  return createHash('sha1').update('blob ' + Buffer.byteLength(text) + '\0').update(text).digest('hex');
}

function winget(release, publish) {
  const first = api(upstream + '/pulls/524100');
  if (!first.merged) {
    check(first.state === 'open' && first.head.repo.full_name === 'javahbp-cpu/winget-pkgs', '请核对首次收录状态');
    const initial = readManifests(fork, first.head.sha, '3.9.0');
    const preview = renderWinget(initial, '3.9.0', release);
    validate(preview);
    if (release.version === '3.9.0') check(JSON.stringify(initial) === JSON.stringify(preview), '首次 PR 与正式版不一致');
    console.log('Waiting for ' + first.html_url + ' — no duplicate PR');
    check(!publish || release.version === '3.9.0', '首次收录后请重跑');
    return;
  }
  const base = api(upstream + '/commits/master');
  const entries = api(upstream + '/contents/' + root + '?ref=' + base.sha);
  const old = entries.map(e => e.name).filter(v => semver.test(v)).sort(compare).at(-1);
  check(old && compare(release.version, old) >= 0, 'WinGet 已有更高版本或路径变化');
  const current = readManifests(upstream, base.sha, old);
  const files = renderWinget(current, old, release);
  validate(files);
  if (old === release.version) {
    check(JSON.stringify(files) === JSON.stringify(current), 'WinGet 同版本摘要不一致');
    return console.log('WinGet is current');
  }
  if (!publish) return console.log('WinGet dry run ' + old + ' -> ' + release.version);
  if (process.env.GITHUB_ACTIONS) check(process.env.WINGET_AUTH === 'true', '请先配置 WINGET_TOKEN');
  check(api('user').login === 'javahbp-cpu', '请核对 WinGet 提交账号');
  submitWinget(release, base, files);
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const [, , target, flag] = process.argv;
  check(['verify', 'scoop', 'winget'].includes(target) && (!flag || flag === '--publish'), 'Expected verify|scoop|winget [--publish]');
  // 只有当前工作流内部可复用上一步已验证的附件摘要。本机单独调用时总是重新核验。
  const release = process.env.GITHUB_ACTIONS && target !== 'verify' && process.env.VERIFIED_RELEASE
    ? JSON.parse(process.env.VERIFIED_RELEASE) : verifiedRelease(process.env.RELEASE_TAG);
  check(semver.test(release.version) && /^[a-f0-9]{64}$/.test(release.portableHash) &&
    /^[A-F0-9]{64}$/.test(release.setupHash), '无效发布信息');
  if (target === 'verify') {
    if (process.env.GITHUB_OUTPUT) appendFileSync(process.env.GITHUB_OUTPUT, 'release=' + JSON.stringify(release) + '\n');
  } else (target === 'scoop' ? scoop : winget)(release, flag === '--publish');
}
