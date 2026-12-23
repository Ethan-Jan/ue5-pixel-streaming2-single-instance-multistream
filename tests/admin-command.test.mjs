// 后管命令协议的纯函数测试：白名单构造、保留字拒绝与 DataChannel 重试。
import test from 'node:test';
import assert from 'node:assert/strict';
import { COMMANDS, SCENE_TAGS, buildCommand, sendCommand } from '../web/admin-commands.js';

test('buildSetCamera produces exact whitelisted payload', () => {
  const c = buildCommand(COMMANDS.SET_CAMERA, { streamId: 's2', location: [1, 2, 3], rotation: [0, 90, 0], fov: 75 });
  assert.deepEqual(c, { cmd: 'setCamera', streamId: 's2', location: [1, 2, 3], rotation: [0, 90, 0], fov: 75 });
});

test('other three commands and unknown command rejection', () => {
  assert.deepEqual(buildCommand(COMMANDS.RESET_CAMERA, { streamId: 's1' }), { cmd: 'resetCamera', streamId: 's1' });
  assert.deepEqual(buildCommand(COMMANDS.SET_QUALITY, { quality: 'Low' }), { cmd: 'setQuality', quality: 'Low' });
  assert.deepEqual(buildCommand(COMMANDS.SET_SCENE_VISIBLE, { tag: 'Machine', visible: false }), { cmd: 'setSceneVisible', tag: 'Machine', visible: false });
  assert.throws(() => buildCommand('evil', {}), /unknown command/);
  assert.throws(() => buildCommand(COMMANDS.SET_QUALITY, { quality: 'Ultra' }), /quality/);
  assert.throws(() => buildCommand(COMMANDS.SET_CAMERA, { streamId: 's9' }), /location/);
});

// 复核最终评审：tag 必须按 FactoryScene.cpp 实际分组白名单校验，枚举与 UE 侧镜像一致。
test('setSceneVisible only accepts tags used by FactoryScene.cpp', () => {
  assert.deepEqual(SCENE_TAGS, ['Ground', 'Building', 'Tank', 'Machine', 'Conveyor']);
  for (const tag of SCENE_TAGS) {
    assert.equal(buildCommand(COMMANDS.SET_SCENE_VISIBLE, { tag, visible: true }).tag, tag);
  }
  assert.throws(() => buildCommand(COMMANDS.SET_SCENE_VISIBLE, { tag: 'Evil', visible: true }), /tag/);
  assert.throws(() => buildCommand(COMMANDS.SET_SCENE_VISIBLE, { tag: '', visible: false }), /tag/);
});

test('rejects the official ConsoleCommand reserved key', () => {
  assert.throws(() => buildCommand(COMMANDS.SET_CAMERA, { streamId: 's1', location: [0, 0, 0], rotation: [0, 0, 0], ConsoleCommand: 'stat fps' }), /ConsoleCommand/);
});

test('sendCommand retries while DataChannel is closed', async () => {
  let calls = 0;
  const stream = { emitCommand: () => { calls++; return calls >= 3; } };
  const ok = await sendCommand(() => stream, buildCommand(COMMANDS.RESET_CAMERA, { streamId: 's1' }), { retries: 5, delayMs: 0 });
  assert.equal(ok, true);
  assert.equal(calls, 3);
});

test('sendCommand gives up after retries', async () => {
  const stream = { emitCommand: () => false };
  assert.equal(await sendCommand(() => stream, { cmd: 'resetCamera', streamId: 's1' }, { retries: 2, delayMs: 0 }), false);
});
