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

// spec §后管 UI：静态项控件、独立场景分区、地图复选框与产物路径。
test('static config controls, scene section, map checkboxes and product path', () => {
  for (const id of ['streams', 'resX', 'resY', 'fps', 'defaultMap', 'product']) {
    assert.match(html, new RegExp(`id="${id}"`));
  }
  assert.match(html, /需应用重启/);
  assert.match(html, /<div id="maps"><\/div>/);
  assert.doesNotMatch(html, /<textarea id="maps"/);
  const scene = html.match(/<fieldset><legend>场景[\s\S]*?<\/fieldset>/);
  assert.ok(scene);
  for (const id of ['tag', 'visible', 'applyScene']) assert.match(scene[0], new RegExp(`id="${id}"`));
  const camera = html.match(/<fieldset><legend>镜头[\s\S]*?<\/fieldset>/);
  assert.ok(camera);
  assert.doesNotMatch(camera[0], /id="tag"/);
});

// 复核最终评审：tag 用镜像枚举的下拉，镜头字段按选中工位预填且空值显式报错。
test('tag select mirrors SCENE_TAGS and camera fields are prefilled', () => {
  assert.match(html, /<select id="tag"><\/select>/);
  assert.doesNotMatch(html, /<input id="tag"/);
  assert.match(js, /SCENE_TAGS/);
  assert.match(js, /function fillCamera\(\)/);
  assert.match(js, /\$\('streamId'\)\.onchange = fillCamera/);
  assert.match(js, /lookAtRotation/);
  assert.match(js, /镜头字段/);
});

test('wiring reads /api/maps, config fields, checkboxes and exePath', () => {
  assert.match(js, /\/api\/maps/);
  assert.match(js, /createElement\('input'\)/);
  assert.match(js, /type = 'checkbox'/);
  assert.match(js, /exePath/);
  assert.match(js, /\$\('product'\)/);
  for (const id of ['streams', 'resX', 'resY', 'fps', 'defaultMap']) {
    assert.match(js, new RegExp(`\\$\\('${id}'\\)`));
  }
});
