import { createHash, createPublicKey, verify } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { setTimeout as sleep } from 'node:timers/promises';
import { pathToFileURL } from 'node:url';

const github = 'https://github.com/javahbp-cpu/panZip';
const gitee = 'https://gitee.com/hu_bao_pan/panZip';
const ghApi = 'https://api.github.com/repos/javahbp-cpu/panZip';
const gtApi = 'https://gitee.com/api/v5/repos/hu_bao_pan/panZip';
const versionTag = /^v(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)$/;
const digest = data => createHash('sha256').update(data).digest('hex');

function check(ok, message) {
  if (!ok) throw new Error(message);
}

function updateKey() {
  const header = readFileSync(new URL('../../src/update_key.hpp', import.meta.url), 'utf8');
  // Windows BCRYPT_ECCPUBLIC_BLOB 的头部之后是两个大端坐标。
  const [, x, y] = header.match(/updateKey\[\]="4543533120000000([\da-f]{64})([\da-f]{64})"/i);
  const encode = hex => Buffer.from(hex, 'hex').toString('base64url');
  return createPublicKey({ format: 'jwk', key: { kty: 'EC', crv: 'P-256', x: encode(x), y: encode(y) } });
}

export function verifyUpdates(files, version, key = updateKey()) {
  const exe = files.get('panZip.exe');
  const expected = [version, String(exe.length), digest(exe).toUpperCase()];
  let notes;
  for (const [file, platform] of [['panZip.update', 'FengZip-Windows-x64-v1'],
                                 ['panZip.v2.update', 'panZip-Windows-x64-v2'],
                                 ['panZip.v3.update', 'panZip-Windows-x64-v3']]) {
    if (file === 'panZip.v3.update' && !files.has(file) && !needsTranslations(version)) break;
    const raw = files.get(file);
    check(raw && raw.length <= (file === 'panZip.v3.update' ? 16384 : file === 'panZip.v2.update' ? 1024 : 511),
      '清单缺失或过大 ' + file);
    const split = raw.lastIndexOf(0x7c);
    const payload = raw.subarray(0, split);
    const signature = raw.subarray(split + 1).toString();
    check(split > 0 && /^[0-9a-f]{128}$/i.test(signature) &&
      verify('sha256', payload, { key, dsaEncoding: 'ieee-p1363' }, Buffer.from(signature, 'hex')),
      '签名无效 ' + file);
    const fields = new TextDecoder('utf-8', { fatal: true }).decode(payload).split('|');
    check(fields.slice(0, 4).join('|') === [platform, ...expected].join('|') &&
      fields.length === (file === 'panZip.update' ? 4 : file === 'panZip.v2.update' ? 5 : 14),
      '清单与版本或程序不一致 ' + file);
    if (fields.length === 4) continue;
    notes ??= fields[4];
    check(notes === fields[4], '多语言清单与旧版清单原文不一致');
    for (const [index, group] of fields.slice(4).entries()) {
      const lines = group.split('\n');
      check(lines.length <= 3 && lines.length === notes.split('\n').length &&
        lines.every(line => line && line.length <= (index ? 128 : 36) && line.trim() === line &&
          !/[\p{Cc}\u200B-\u200F\u2028-\u202E\u2066-\u2069\uFEFF]/u.test(line)), '更新说明异常 ' + file);
    }
  }
}

// 已发布的历史版本仍可只读复核，后续正式版必须带齐三代清单。
function needsTranslations(version) {
  return version.localeCompare('3.9.0', 'en', { numeric: true }) > 0;
}

export function releaseFiles(release, version) {
  const source = release.assets.filter(a => /^7z\d+-src\.tar\.xz$/.test(a.name));
  check(source.length === 1, '需要唯一的 7-Zip 源码包');
  const files = ['panZip-' + version + '-x64-Setup.exe', 'panZip.exe', source[0].name,
                 'panZip.update', 'panZip.v2.update'];
  if (needsTranslations(version) || release.assets.some(a => a.name === 'panZip.v3.update')) files.push('panZip.v3.update');
  return files.map(name => {
    const matches = release.assets.filter(a => a.name === name);
    const asset = matches[0];
    check(matches.length === 1 && asset.state === 'uploaded' && asset.size > 0 &&
      asset.size <= 100 * 1024 * 1024 && /^sha256:[0-9a-f]{64}$/.test(asset.digest),
      'GitHub 附件缺失或无效 ' + name);
    return asset;
  });
}

function releaseBody(release, files) {
  const path = '/releases/download/' + release.tag_name + '/';
  let body = release.body || '';
  for (const name of files.keys()) body = body.replaceAll(github + path + name, gitee + path + name);
  return body.trim() + '\n\n[全部附件（含 Linux 预览包和旧版更新文件）](' +
    github + '/releases/tag/' + release.tag_name + ')';
}

// 只重试读取。写入超时后由下次运行重新核对远端，避免重复创建和上传。
async function request(url, options = {}, allowMissing = false) {
  const write = !!options.method;
  // 跨境上传可能超过普通 API 的时限。超时后仍由下次运行先核对附件。
  const timeout = options.body instanceof FormData ? 12 * 60_000 : 90_000;
  for (let attempt = 0; ; attempt++) {
    let response;
    let reason = '网络错误';
    try {
      response = await fetch(url, {
        ...options, redirect: options.headers || write ? 'error' : 'follow',
        signal: AbortSignal.timeout(timeout)
      });
      if (allowMissing && response.status === 404) return null;
      if (response.ok) {
        if (write) return;
        if (options.headers) return await response.json();
        return Buffer.from(await response.arrayBuffer());
      }
    } catch (error) {
      // 不输出含认证信息的请求、重定向网址或远端错误正文。
      if (error.name === 'TimeoutError') reason = '超时 ' + timeout / 1000 + ' 秒';
      else if (/^[A-Z0-9_]{2,40}$/.test(error.cause?.code)) reason = error.cause.code;
    }
    const status = response?.status;
    if (write || attempt >= 2 || (status >= 400 && status < 500 && status !== 429)) {
      throw new Error((options.method || 'GET') + ' ' + url + ' 失败 ' + (status ?? reason));
    }
    await sleep(2000 * (attempt + 1));
  }
}

export async function syncRelease({ tag, verifyOnly = true, token, githubToken,
                                    key = updateKey(), http = request, wait = sleep }) {
  check(versionTag.test(tag), '仅支持 v主版本.次版本.补丁号');
  check(verifyOnly || token, '请先配置 GITEE_TOKEN');
  const version = tag.slice(1);
  const gh = path => http(ghApi + path, { headers: githubToken ?
    { Authorization: 'Bearer ' + githubToken } : {} });
  const gtHeaders = token ? { Authorization: 'Bearer ' + token } : {};
  const gt = path => http(gtApi + path, { headers: gtHeaders }, true);
  const getRelease = () => gt('/releases/tags/' + tag);
  const write = (method, path, data) => {
    const form = data instanceof FormData;
    const headers = { ...gtHeaders };
    if (!form) headers['Content-Type'] = 'application/json';
    return http(gtApi + '/releases' + path, { method, headers, body: form ? data : JSON.stringify(data) });
  };

  const release = await gh('/releases/tags/' + tag);
  check(release.tag_name === tag && release.draft === false && release.prerelease === false,
    '仅同步 GitHub 正式版');
  const { sha } = await gh('/commits/' + tag);
  check(/^[a-f0-9]{40}$/.test(sha), 'GitHub 标签无效');
  if (token) {
    const user = await http('https://gitee.com/api/v5/user', { headers: gtHeaders });
    const repo = await http(gtApi, { headers: gtHeaders });
    check(Number.isSafeInteger(user.id) && user.id === repo.owner?.id, 'GITEE_TOKEN 与目标仓库所有者不符');
    console.log('Gitee 令牌身份和仓库所有者一致');
  }

  const files = new Map();
  for (const asset of releaseFiles(release, version)) {
    const data = await http(github + '/releases/download/' + tag + '/' + asset.name);
    check(data.length === asset.size && 'sha256:' + digest(data) === asset.digest,
      'GitHub 附件校验失败 ' + asset.name);
    files.set(asset.name, data);
  }
  verifyUpdates(files, version, key);
  console.log(tag + ' GitHub 附件和签名清单校验通过');

  // Git 标签由 Gitee 的单向镜像创建。等待同步，禁止用分支头代替标签。
  async function checkTag() {
    for (let attempt = 0; ; attempt++) {
      const commit = await gt('/commits/' + tag);
      if (commit) {
        check(commit.sha === sha, '两边的标签提交不一致');
        return;
      }
      check(attempt < 20, 'Gitee 尚未同步标签，请稍后重新运行');
      await wait(15000);
    }
  }
  await checkTag();
  const marker = '<!-- panZip-mirror ' + sha + ' -->';
  const details = { tag_name: tag, name: release.name || tag, body: releaseBody(release, files) };
  const checkLatest = async () => {
    check((await gh('/releases/latest')).tag_name === tag, '只允许发布 GitHub 最新正式版');
    const latest = await gt('/releases/latest');
    if (latest && latest.tag_name !== tag) {
      check(versionTag.test(latest.tag_name) && tag.localeCompare(latest.tag_name, 'en', { numeric: true }) > 0,
        '禁止回退 Gitee 正式版');
    }
  };
  let target = await getRelease();
  if (!target) {
    check(!verifyOnly, 'Gitee 缺少发行版');
    await checkLatest();
    await write('POST', '', { ...details, body: details.body + '\n\n' + marker,
      target_commitish: sha, prerelease: true });
    target = await getRelease();
  }
  function validateTarget(item) {
    check(item?.tag_name === tag && item.target_commitish === sha && Number.isSafeInteger(item.id),
      'Gitee 发行版与目标提交不符');
  }
  validateTarget(target);
  const path = '/' + target.id;
  const staging = target.prerelease === true && target.body?.includes(marker);
  check(target.prerelease === false || (staging && !verifyOnly), '不能接管其他预发行版或未完成的同步');
  const missing = [];
  for (const [name, data] of files) {
    if (!target.assets.some(a => a.name === name)) {
      missing.push(name);
      continue;
    }
    const copy = await http(gitee + '/releases/download/' + tag + '/' + name);
    check(copy.equals(data), 'Gitee 同名文件内容不同，停止同步 ' + name);
    console.log('一致 ' + name);
  }
  if (!staging) {
    check(missing.length === 0, '已公开版本缺少附件，请检查 ' + missing.join(', '));
    console.log(tag + ' 已同步，无需写入');
    return;
  }
  await checkLatest();
  for (const name of missing) {
    const form = new FormData();
    form.append('file', new Blob([files.get(name)]), name);
    console.log('正在上传 ' + name);
    await write('POST', path + '/attach_files', form);
    const copy = await http(gitee + '/releases/download/' + tag + '/' + name);
    check(copy.equals(files.get(name)), 'Gitee 上传后校验失败 ' + name);
    console.log('已上传并校验 ' + name);
  }
  await checkTag();
  await checkLatest();
  target = await getRelease();
  validateTarget(target);
  check('/' + target.id === path && target.prerelease === true && target.body?.includes(marker) &&
    [...files.keys()].every(name => target.assets.some(a => a.name === name)), 'Gitee 预发行版已变化');
  await write('PATCH', path, { ...details, prerelease: false });
  const published = await gt('/releases/latest');
  validateTarget(published);
  check(published.id === target.id && published.prerelease === false, 'Gitee 正式版未生效');
  console.log(tag + ' Gitee 发布完成');
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  syncRelease({
    tag: process.env.RELEASE_TAG, verifyOnly: process.env.VERIFY_ONLY !== 'false',
    token: process.env.GITEE_TOKEN, githubToken: process.env.GITHUB_TOKEN
  }).catch(error => {
    console.error(error.message);
    process.exitCode = 1;
  });
}
