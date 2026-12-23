import test from 'node:test';
import assert from 'node:assert/strict';
import { mkdtemp, readFile, writeFile } from 'node:fs/promises';
import { readFileSync as readText } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { validateConfig, loadConfig, saveConfig, DEFAULT_SPAWN_POINTS } from '../admin/config.mjs';

const validPath = fileURLToPath(new URL('../Config/sessions.json', import.meta.url));
const valid = () => JSON.parse(readText(validPath, 'utf8'));

test('repo config validates', async () => {
  assert.deepEqual(validateConfig(await loadConfig(validPath)), { ok: true, errors: [] });
});

test('rejects duplicate stream ids and unknown top-level keys', () => {
  const cfg = valid();
  cfg.streams[1].id = cfg.streams[0].id;
  assert.match(validateConfig(cfg).errors.join(' '), /streams\[\]\.id/);
  const withExtra = { ...valid(), surprise: 1 };
  assert.match(validateConfig(withExtra).errors.join(' '), /unknown/);
});

test('rejects too few spawn points and non-finite numbers', () => {
  const cfg = valid();
  cfg.spawnPoints = cfg.spawnPoints.slice(0, 2);
  assert.match(validateConfig(cfg).errors.join(' '), /spawnPoints/);
  const bad = valid();
  bad.instance.width = '1280';
  assert.match(validateConfig(bad).errors.join(' '), /instance.width/);
});

test('rejects bad ports, quality, map and commandStream', () => {
  const cases = [
    (c) => { c.server.playerPort = 99999; },
    (c) => { c.instance.quality = 'Ultra'; },
    (c) => { c.instance.map = 'C:/Maps/Factory'; },
    (c) => { c.admin.commandStream = 'nope'; },
    (c) => { c.scene.maps = ['/Game/Maps/Other']; }
  ];
  for (const mutate of cases) {
    const cfg = valid();
    mutate(cfg);
    assert.equal(validateConfig(cfg).ok, false);
  }
});

test('saveConfig is atomic and keeps 2-space indentation', async () => {
  const dir = await mkdtemp(join(tmpdir(), 'admin-config-'));
  const p = join(dir, 'sessions.json');
  await writeFile(p, '{"stale":true}');
  const cfg = await loadConfig(validPath);
  await saveConfig(p, cfg);
  const text = await readFile(p, 'utf8');
  assert.equal(JSON.parse(text).admin.port, 8090);
  assert.match(text, /\n  "server":/);
  assert.ok(text.endsWith('\n'));
  assert.equal(DEFAULT_SPAWN_POINTS.length, 8);
});
