// 后管页面静态契约：DOM id 齐全、接线只用白名单命令与同源 REST。
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
const html = readFileSync(fileURLToPath(new URL('../web/admin.html', import.meta.url)), 'utf8');
const js = readFileSync(fileURLToPath(new URL('../web/admin.js', import.meta.url)), 'utf8');

test('page has iframe preview and all control ids', () => {
  assert.match(html, /id="preview"/);
  for (const id of ['streamId','locX','locY','locZ','pitch','yaw','fov','applyCamera','resetCamera','quality','applyQuality','applyConfig','rebuild','tag','visible','applyScene','spawnPoints','maps','assets','status','job','conn']) {
    assert.match(html, new RegExp(`id="${id}"`));
  }
});

test('wiring uses command builders, same-origin iframe and REST endpoints', () => {
  assert.match(js, /admin-commands\.js/);
  assert.match(js, /buildCommand/);
  assert.match(js, /sendCommand/);
  assert.match(js, /\/api\/player-url/);
  assert.match(js, /\/api\/apply/);
  assert.match(js, /\/api\/rebuild/);
  assert.match(js, /\/api\/job/);
  assert.match(js, /contentWindow\.pixelStreaming/);
});
