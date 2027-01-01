import test from 'node:test';
import assert from 'node:assert/strict';
import { createHash, generateKeyPairSync, sign } from 'node:crypto';
import { syncRelease } from './gitee-release.mjs';

const { privateKey, publicKey } = generateKeyPairSync('ec', { namedCurve: 'prime256v1' });
const tag = 'v3.5.6';
const sha = 'a'.repeat(40);
const hash = b => createHash('sha256').update(b).digest('hex');
const signed = payload => Buffer.from(payload + '|' + sign('sha256', Buffer.from(payload),
  { key: privateKey, dsaEncoding: 'ieee-p1363' }).toString('hex'));

function fixture() {
  const exe = Buffer.from('portable');
  const fields = '|3.5.6|' + exe.length + '|' + hash(exe).toUpperCase();
  const files = {
    'panZip-3.5.6-x64-Setup.exe': Buffer.from('installer'),
    'panZip.exe': exe,
    '7z2606-src.tar.xz': Buffer.from('source'),
    'panZip.update': signed('FengZip-Windows-x64-v1' + fields),
    'panZip.v2.update': signed('panZip-Windows-x64-v2' + fields + '|说明一\n说明二'),
    'FengZip.exe': exe
  };
  const release = { tag_name: tag, draft: false, prerelease: false, name: 'panZip 3.5.6',
    body: '[下载](https://github.com/javahbp-cpu/panZip/releases/download/v3.5.6/panZip.exe)',
    get assets() {
      return Object.entries(files).map(([name, b]) =>
        ({ name, size: b.length, digest: 'sha256:' + hash(b), state: 'uploaded' }));
    }
  };
  const writes = [];
  const state = { files, release, writes, target: null, copies: {}, commit: { sha }, userId: 1 };
  const http = async (url, { method, headers, body } = {}) => {
    const { host, pathname } = new URL(url);
    const name = pathname.split('/').at(-1);
    if (pathname.includes('/releases/download/')) {
      assert.equal(headers, undefined);
      return host === 'github.com' ? files[name] : state.copies[name];
    }
    if (host === 'api.github.com') {
      assert.equal(headers.Authorization, 'Bearer github');
      return pathname.includes('/commits/') ? { sha } : release;
    }
    assert.equal(host, 'gitee.com');
    if (pathname === '/api/v5/user') {
      assert.equal(headers.Authorization, 'Bearer gitee');
      return { id: state.userId };
    }
    const path = pathname.slice('/api/v5/repos/hu_bao_pan/panZip'.length);
    assert.equal(headers.Authorization, state.token === undefined ? undefined : 'Bearer ' + state.token);
    if (!method) assert.equal(headers['Content-Type'], undefined);
    if (!path) return { owner: { id: 1 } };
    if (path === '/commits/' + tag) return state.commit;
    if (path === '/releases/tags/' + tag) return state.target;
    if (path === '/releases/latest') return state.target?.prerelease === false ?
      state.target : { tag_name: state.latest || 'v3.5.5' };
    if (path === '/releases' && method === 'POST') {
      assert.equal(state.target, null);
      state.target = { ...JSON.parse(body), id: 42, assets: [] };
      assert.equal(state.target.prerelease, true);
      writes.push('create');
    } else if (path === '/releases/42/attach_files' && method === 'POST') {
      assert.equal(state.target.prerelease, true);
      const file = body.get('file');
      assert.ok(!state.copies[file.name]);
      if (state.fail === file.name) throw new Error('网络中断');
      state.copies[file.name] = Buffer.from(await file.arrayBuffer());
      state.target.assets.push({ name: file.name });
      writes.push(file.name);
    } else if (path === '/releases/42' && method === 'PATCH') {
      Object.assign(state.target, JSON.parse(body));
      writes.push('publish');
    } else assert.fail(path);
  };
  state.run = (opts = {}) => {
    state.token = 'token' in opts ? opts.token : 'gitee';
    return syncRelease({ tag, key: publicKey, token: state.token, githubToken: 'github',
      verifyOnly: false, http, wait: async () => { state.commit = { sha }; }, ...opts });
  };
  return state;
}

test('等待标签，上传五个文件后转正，重跑保留手工说明', async () => {
  const s = fixture();
  s.commit = null;
  await s.run();
  assert.deepEqual(s.writes, ['create', ...Object.keys(s.files).slice(0, 5), 'publish']);
  assert.equal(s.target.prerelease, false);
  assert.match(s.target.body, /https:\/\/gitee.com\/hu_bao_pan\/panZip\/releases\/download/);
  assert.ok(!s.target.body.includes('<!--'));
  s.target.body = '手工说明';
  s.writes.length = 0;
  await s.run();
  await s.run({ verifyOnly: true, token: undefined });
  assert.equal(s.target.body, '手工说明');
  assert.deepEqual(s.writes, []);
});

test('断点重跑只补齐未上传的附件', async () => {
  const s = fixture();
  s.fail = 'panZip.update';
  await assert.rejects(s.run(), /网络中断/);
  assert.equal(s.target.prerelease, true);
  s.fail = null;
  s.writes.length = 0;
  await s.run();
  assert.deepEqual(s.writes, ['panZip.update', 'panZip.v2.update', 'publish']);
});

test('遇到同名异件停止，不覆盖也不转正', async () => {
  const s = fixture();
  s.fail = 'panZip.update';
  await assert.rejects(s.run(), /网络中断/);
  s.copies['panZip.exe'] = Buffer.from('unexpected');
  s.writes.length = 0;
  await assert.rejects(s.run(), /同名文件/);
  assert.deepEqual(s.writes, []);
});

for (const [label, change, error] of [
  ['草稿', s => { s.release.draft = true; }, /正式版/],
  ['预发布', s => { s.release.prerelease = true; }, /正式版/],
  ['提交不一致', s => { s.commit.sha = 'b'.repeat(40); }, /标签提交/],
  ['非仓库所有者', s => { s.userId = 2; }, /所有者/],
  ['回退版本', s => { s.latest = 'v3.5.10'; }, /禁止回退/],
  ['缺少清单', s => { delete s.files['panZip.update']; }, /缺失/],
  ['篡改清单', s => { s.files['panZip.v2.update'][8] ^= 1; }, /签名无效/],
  ['程序被替换', s => { s.files['panZip.exe'] = Buffer.from('bad'); }, /清单与版本/],
  ['手工预发布', s => { s.target = { tag_name: tag, id: 1, target_commitish: sha, prerelease: true }; }, /不能接管/]
]) {
  test(label + '时不写入', async () => {
    const s = fixture();
    change(s);
    await assert.rejects(s.run(), error);
    assert.deepEqual(s.writes, []);
  });
}

test('只读检查和非法输入不创建版本', async () => {
  const s = fixture();
  await assert.rejects(s.run({ verifyOnly: true }), /缺少发行版/);
  await assert.rejects(s.run({ token: undefined }), /GITEE_TOKEN/);
  await assert.rejects(s.run({ tag: 'v3.5.6/other' }), /仅支持/);
  assert.deepEqual(s.writes, []);
});

test('同步十种语言的签名说明，拒绝缺少译文、签名损坏或原文不一致', async () => {
  const s = fixture();
  const name = 'panZip.v3.update';
  const payload = 'panZip-Windows-x64-v3|3.5.6|8|' + hash(s.files['panZip.exe']).toUpperCase() +
    '|说明一\n说明二' + '|First\nSecond'.repeat(9);
  s.files[name] = signed(payload);
  await s.run();
  assert.deepEqual(s.copies[name], s.files[name]);
  for (const bad of [payload.replace('First\n', ''), payload.replace('说明一', '不同'), payload + '|extra']) {
    s.files[name] = signed(bad);
    await assert.rejects(s.run(), /清单|更新说明/);
  }
  s.files[name] = signed(payload);
  s.files[name][100] ^= 1;
  await assert.rejects(s.run(), /签名无效/);
});
