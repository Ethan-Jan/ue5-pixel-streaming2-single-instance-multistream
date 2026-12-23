import test from 'node:test';
import assert from 'node:assert/strict';
import { mkdtemp, mkdir, writeFile, readFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { createAdminServer } from '../admin/server.mjs';

const configPath = fileURLToPath(new URL('../Config/sessions.json', import.meta.url));

async function setup(opts = {}) {
  const dir = await mkdtemp(join(tmpdir(), 'admin-api-'));
  const wwwDir = join(dir, 'www'); const webDir = join(dir, 'web');
  const assetsDir = join(dir, 'assets'); const logsDir = join(dir, 'logs');
  const mapsDir = join(dir, 'maps'); const exePathFile = join(dir, 'exe-path.txt');
  await Promise.all([mkdir(wwwDir), mkdir(webDir), mkdir(assetsDir), mkdir(logsDir), mkdir(mapsDir)]);
  await writeFile(join(wwwDir, 'player.html'), '<html>official</html>');
  await writeFile(join(webDir, 'admin.html'), '<html>admin</html>');
  await writeFile(join(assetsDir, 'Pump.uasset'), 'x');
  await writeFile(join(mapsDir, 'Factory.umap'), 'x');
  await writeFile(join(mapsDir, 'Zeta.umap'), 'x');
  await writeFile(join(mapsDir, 'notes.txt'), 'ignore me');
  await writeFile(join(logsDir, 'instance.out.log'), '[FactoryMultiStream] 3/3 independent streams active\n[FactoryCommand] ERROR: bad cmd\n');
  const server = createAdminServer({ configPath, wwwDir, webDir, assetsDir, logsDir, mapsDir, exePathFile, port: 0, runScript: async () => {}, ...opts });
  await new Promise((r) => server.listen(0, '127.0.0.1', r));
  const base = `http://127.0.0.1:${server.address().port}`;
  return { server, base, dir, exePathFile };
}

test('serves admin page and official www from same origin', async () => {
  const { server, base } = await setup();
  assert.match(await (await fetch(`${base}/admin.html`)).text(), /admin/);
  assert.match(await (await fetch(`${base}/player.html`)).text(), /official/);
  const blocked = await fetch(`${base}/../package.json`);
  assert.ok(blocked.status === 404 || blocked.status === 400);
  await new Promise((r) => server.close(r));
});

test('GET /api/config returns repo config', async () => {
  const { server, base } = await setup();
  const cfg = await (await fetch(`${base}/api/config`)).json();
  assert.equal(cfg.admin.commandStream, 's1');
  await new Promise((r) => server.close(r));
});

test('PUT /api/config validates before writing', async () => {
  const { server, dir } = await setup();
  const local = join(dir, 'sessions.json');
  const s = createAdminServer({ configPath: local, wwwDir: join(dir, 'www'), webDir: join(dir, 'web'), assetsDir: join(dir, 'assets'), logsDir: join(dir, 'logs'), port: 0, runScript: async () => {} });
  await new Promise((r) => s.listen(0, '127.0.0.1', r));
  const url = `http://127.0.0.1:${s.address().port}`;
  const bad = await fetch(`${url}/api/config`, { method: 'PUT', headers: { 'content-type': 'application/json' }, body: JSON.stringify({ surprise: 1 }) });
  assert.equal(bad.status, 400);
  await assert.rejects(readFile(local, 'utf8'), /ENOENT/);
  await new Promise((r) => s.close(r));
  await new Promise((r) => server.close(r));
});

test('GET /api/status filters log lines; GET /api/assets lists dropped assets', async () => {
  const { server, base } = await setup();
  const status = await (await fetch(`${base}/api/status`)).json();
  assert.ok(status.lines.some((l) => l.includes('[FactoryCommand]')));
  const assets = await (await fetch(`${base}/api/assets`)).json();
  assert.deepEqual(assets.files, ['Pump.uasset']);
  await new Promise((r) => server.close(r));
});

// 地图复选框候选项来自 Content/Maps/*.umap，绝不把普通文件当地图。
test('GET /api/maps derives /Game/Maps names from .umap files', async () => {
  const { server, base } = await setup();
  assert.deepEqual(await (await fetch(`${base}/api/maps`)).json(), { maps: ['/Game/Maps/Factory', '/Game/Maps/Zeta'] });
  await new Promise((r) => server.close(r));
});

// 产物路径由 package.ps1 成功后写入；文件缺失时为空串，不改 lines 语义。
test('GET /api/status reports exePath when Build/exe-path.txt exists', async () => {
  const { server, base, exePathFile } = await setup();
  const empty = await (await fetch(`${base}/api/status`)).json();
  assert.equal(empty.exePath, '');
  assert.ok(empty.lines.some((l) => l.includes('[FactoryCommand]')));
  await writeFile(exePathFile, 'C:\\Build\\Windows\\FactoryCloud.exe\n', 'utf8');
  const filled = await (await fetch(`${base}/api/status`)).json();
  assert.equal(filled.exePath, 'C:\\Build\\Windows\\FactoryCloud.exe');
  assert.deepEqual(filled.lines, empty.lines);
  await new Promise((r) => server.close(r));
});

test('POST /api/apply is single-flight and GET /api/job reports status', async () => {
  const { server, base } = await setup();
  const first = await (await fetch(`${base}/api/apply`, { method: 'POST' })).json();
  assert.equal(first.ok, true);
  const job = await (await fetch(`${base}/api/job`)).json();
  assert.ok(['running', 'ok'].includes(job.status));
  assert.equal(job.name, 'apply');
  await new Promise((r) => server.close(r));
});

// 重建专用 server：ini 指向临时目录，慢脚本让作业保持 running，不触碰 tracked 配置。
async function setupRebuild(held) {
  const iniDir = await mkdtemp(join(tmpdir(), 'admin-rebuild-'));
  const gameIni = join(iniDir, 'DefaultGame.ini'); const engineIni = join(iniDir, 'DefaultEngine.ini');
  await writeFile(gameIni, '; 中文注释\n[/Script/UnrealEd.ProjectPackagingSettings]\n+MapsToCook=(FilePath="/Game/Maps/Old")\n+DirectoriesToAlwaysCook=(Path="/Engine/BasicShapes")\n');
  await writeFile(engineIni, '[/Script/EngineSettings.GameMapsSettings]\nGameDefaultMap=/Game/Maps/Old.Old\n');
  const { server, base } = await setup({ gameIni, engineIni, runScript: async () => { await held; } });
  return { server, base, gameIni, engineIni };
}

const jobAt = async (base) => (await fetch(`${base}/api/job`)).json();

async function settle(base) {
  for (let i = 0; i < 50 && (await jobAt(base)).status === 'running'; i++) await new Promise((r) => setImmediate(r));
  assert.equal((await jobAt(base)).status, 'ok');
}

test('POST /api/rebuild returns 409 while a job is running without rewriting ini', async () => {
  let release;
  const held = new Promise((r) => { release = r; });
  const { server, base, gameIni, engineIni } = await setupRebuild(held);
  const first = await fetch(`${base}/api/rebuild`, { method: 'POST' });
  assert.equal(first.status, 202);
  assert.match(await readFile(gameIni, 'utf8'), /\+MapsToCook=\(FilePath="\/Game\/Maps\/Factory"\)/);
  assert.match(await readFile(engineIni, 'utf8'), /GameDefaultMap=\/Game\/Maps\/Factory\.Factory/);
  // 放哨兵：并发请求的任何 ini 写入都会被发现。
  const sentinel = '; 第二次请求不得改写\n';
  await Promise.all([writeFile(gameIni, sentinel), writeFile(engineIni, sentinel)]);
  const second = await fetch(`${base}/api/rebuild`, { method: 'POST' });
  assert.equal(second.status, 409);
  assert.deepEqual(await second.json(), { ok: false, error: 'job already running' });
  assert.equal(await readFile(gameIni, 'utf8'), sentinel);
  assert.equal(await readFile(engineIni, 'utf8'), sentinel);
  assert.equal((await fetch(`${base}/api/apply`, { method: 'POST' })).status, 409);
  const job = await jobAt(base);
  assert.equal(job.status, 'running');
  assert.equal(job.name, 'rebuild');
  release();
  await settle(base);
  assert.equal(await readFile(gameIni, 'utf8'), sentinel);
  await new Promise((r) => server.close(r));
});

// 复核最终评审 Critical：stop-all.ps1 会停掉官方 wilbur，两份作业步骤必须先重启信令再起 UE。
test('/api/apply and /api/rebuild restart signalling before starting UE', async () => {
  const calls = [];
  const iniDir = await mkdtemp(join(tmpdir(), 'admin-signalling-'));
  const gameIni = join(iniDir, 'DefaultGame.ini'); const engineIni = join(iniDir, 'DefaultEngine.ini');
  await writeFile(gameIni, '[/Script/UnrealEd.ProjectPackagingSettings]\n+MapsToCook=(FilePath="/Game/Maps/Old")\n');
  await writeFile(engineIni, '[/Script/EngineSettings.GameMapsSettings]\nGameDefaultMap=/Game/Maps/Old.Old\n');
  const { server, base } = await setup({ gameIni, engineIni, runScript: async (script) => { calls.push(script); } });
  assert.equal((await fetch(`${base}/api/apply`, { method: 'POST' })).status, 202);
  await settle(base);
  assert.ok(calls.indexOf('start-server.ps1') > calls.indexOf('stop-all.ps1'));
  assert.equal(calls.indexOf('start-instance.ps1'), calls.indexOf('start-server.ps1') + 1);
  assert.deepEqual(calls, ['stop-all.ps1', 'start-server.ps1', 'start-instance.ps1']);
  calls.length = 0;
  assert.equal((await fetch(`${base}/api/rebuild`, { method: 'POST' })).status, 202);
  await settle(base);
  assert.ok(calls.indexOf('start-server.ps1') > calls.indexOf('stop-all.ps1'));
  assert.equal(calls.indexOf('start-instance.ps1'), calls.indexOf('start-server.ps1') + 1);
  assert.deepEqual(calls, ['package.ps1', 'stop-all.ps1', 'start-server.ps1', 'start-instance.ps1']);
  await new Promise((r) => server.close(r));
});

test('POST /api/rebuild double-click writes cook ini once and never returns 500', async () => {
  let release;
  const held = new Promise((r) => { release = r; });
  const { server, base, gameIni } = await setupRebuild(held);
  const [a, b] = await Promise.all([fetch(`${base}/api/rebuild`, { method: 'POST' }), fetch(`${base}/api/rebuild`, { method: 'POST' })]);
  assert.deepEqual([a.status, b.status].sort(), [202, 409]);
  const game = await readFile(gameIni, 'utf8');
  assert.equal(game.split('\n').filter((l) => l.startsWith('+MapsToCook=')).length, 1);
  assert.match(game, /\+MapsToCook=\(FilePath="\/Game\/Maps\/Factory"\)/);
  release();
  await settle(base);
  await new Promise((r) => server.close(r));
});
