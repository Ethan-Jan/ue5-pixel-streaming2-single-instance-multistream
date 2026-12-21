import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { playerUrl, sessionListHtml } from '../web/app.js';

// 覆盖入口页链接生成与 sessions.json 配置契约（端口、槽位唯一性、默认路数）。

test('playerUrl points at player.html with encoded StreamerId', () => {
  assert.equal(playerUrl('s1'), './player.html?StreamerId=s1');
  assert.equal(playerUrl('a b'), './player.html?StreamerId=a%20b');
});

test('sessionListHtml renders one link per stream and escapes names', () => {
  const html = sessionListHtml([
    { id: 's1', name: '工位 <1>' },
    { id: 's2', name: '工位 2' }
  ]);
  assert.match(html, /href="\.\/player\.html\?StreamerId=s1"/);
  assert.match(html, /工位 &lt;1&gt;/);
  assert.match(html, /StreamerId=s2/);
  assert.equal((html.match(/StreamerId=/g) || []).length, 2);
});

test('sessions.json defines unique valid stream ids and numeric ports', () => {
  const cfg = JSON.parse(readFileSync(new URL('../Config/sessions.json', import.meta.url), 'utf8'));
  assert.ok(Number.isInteger(cfg.server.playerPort));
  assert.ok(Number.isInteger(cfg.server.streamerPort));
  assert.ok(Array.isArray(cfg.streams) && cfg.streams.length >= 3);
  const ids = cfg.streams.map((s) => s.id);
  assert.equal(new Set(ids).size, ids.length);
  for (const id of ids) {
    assert.match(id, /^[a-z0-9][a-z0-9-]*$/);
  }
});

test('sessions.json instance defaults match executable slot count', () => {
  const cfg = JSON.parse(readFileSync(new URL('../Config/sessions.json', import.meta.url), 'utf8'));
  assert.ok(cfg.instance.streams >= 1 && cfg.instance.streams <= cfg.streams.length);
  assert.ok(cfg.instance.width >= 320 && cfg.instance.height >= 240);
  assert.ok(cfg.instance.fps >= 1 && cfg.instance.fps <= 120);
});
