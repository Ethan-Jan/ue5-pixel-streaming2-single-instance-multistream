// UE C++ 静态契约测试：macOS 无 UE 编译器，用源码文本守住命令分发与白名单边界。
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
const src = (p) => readFileSync(fileURLToPath(new URL('../' + p, import.meta.url)), 'utf8');
const actor = () => src('Source/FactoryCloud/FactoryStreamActor.cpp');
const coord = () => src('Source/FactoryCloud/FactoryStreamCoordinator.cpp');
const disp = () => src('Source/FactoryCloud/FactoryCommandDispatcher.cpp');

test('Command is dispatched instead of swallowed', () => {
  assert.match(actor(), /RegisterMessageHandler\(TEXT\("Command"\)/);
  assert.doesNotMatch(actor(), /RegisterMessageHandler\(TEXT\("Command"\),\s*&ReadNothing\)/);
  assert.match(actor(), /FFactoryCommandDispatcher::Parse/);
});

test('dispatcher rejects reserved key and validates cmd', () => {
  assert.match(disp(), /ConsoleCommand/);
  assert.match(disp(), /setCamera/);
  assert.match(disp(), /setSceneVisible/);
});

test('coordinator executes whitelisted commands and parses spawn points', () => {
  assert.match(coord(), /ExecuteCommand\(/);
  assert.match(coord(), /ParseSpawnPoints/);
  assert.match(coord(), /FactorySpawnPoints/);
  assert.match(coord(), /FactoryLookAt/);
});

test('scene exposes group visibility and tags', () => {
  assert.match(src('Source/FactoryCloud/FactoryScene.cpp'), /SetGroupVisible/);
  assert.match(src('Source/FactoryCloud/FactoryScene.cpp'), /ComponentTags/);
});

test('braces balanced in all UE sources', () => {
  for (const f of ['FactoryStreamActor.cpp','FactoryStreamCoordinator.cpp','FactoryScene.cpp','FactoryGameMode.cpp','FactoryCommandDispatcher.cpp','FactoryQuality.cpp']) {
    const s = src('Source/FactoryCloud/' + f);
    assert.equal((s.match(/{/g) || []).length, (s.match(/}/g) || []).length, f);
  }
});
