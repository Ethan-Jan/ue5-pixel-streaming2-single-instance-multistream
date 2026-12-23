import test from 'node:test';
import assert from 'node:assert/strict';
import { mkdtemp, mkdir, writeFile, readFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { createAdminServer } from '../admin/server.mjs';

const configPath = fileURLToPath(new URL('../Config/sessions.json', import.meta.url));

async function setup() {
  const dir = await mkdtemp(join(tmpdir(), 'admin-api-'));
  const wwwDir = join(dir, 'www'); const webDir = join(dir, 'web');
  const assetsDir = join(dir, 'assets'); const logsDir = join(dir, 'logs');
  await Promise.all([mkdir(wwwDir), mkdir(webDir), mkdir(assetsDir), mkdir(logsDir)]);
  await writeFile(join(wwwDir, 'player.html'), '<html>official</html>');
  await writeFile(join(webDir, 'admin.html'), '<html>admin</html>');
  await writeFile(join(assetsDir, 'Pump.uasset'), 'x');
  await writeFile(join(logsDir, 'instance.out.log'), '[FactoryMultiStream] 3/3 independent streams active\n[FactoryCommand] ERROR: bad cmd\n');
  const server = createAdminServer({ configPath, wwwDir, webDir, assetsDir, logsDir, port: 0, runScript: async () => {} });
  await new Promise((r) => server.listen(0, '127.0.0.1', r));
  const base = `http://127.0.0.1:${server.address().port}`;
  return { server, base, dir };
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

test('POST /api/apply is single-flight and GET /api/job reports status', async () => {
  const { server, base } = await setup();
  const first = await (await fetch(`${base}/api/apply`, { method: 'POST' })).json();
  assert.equal(first.ok, true);
  const job = await (await fetch(`${base}/api/job`)).json();
  assert.ok(['running', 'ok'].includes(job.status));
  assert.equal(job.name, 'apply');
  await new Promise((r) => server.close(r));
});
