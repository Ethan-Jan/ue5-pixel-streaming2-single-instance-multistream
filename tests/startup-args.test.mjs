import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const scriptPath = fileURLToPath(new URL('../scripts/start-instance.ps1', import.meta.url));
const coordinatorPath = fileURLToPath(new URL('../Source/FactoryCloud/FactoryStreamCoordinator.cpp', import.meta.url));

// 校验启动参数链路：脚本负责把配置的 StreamId 传给 UE，协调器不得自行生成 ID。

test('start-instance.ps1 forwards configured stream ids to UE', () => {
  const source = readFileSync(scriptPath, 'utf8');
  assert.match(source, /-FactoryStreamIds=/);
});

test('start-instance.ps1 derives stream ids from sessions.json', () => {
  const source = readFileSync(scriptPath, 'utf8');
  assert.match(source, /cfg\.streams \| Select-Object -First \$Streams/);
});

test('coordinator does not generate stream ids locally', () => {
  const source = readFileSync(coordinatorPath, 'utf8');
  assert.doesNotMatch(source, /s%d/);
  assert.match(source, /ParseStreamIds\(/);
});

test('start-instance.ps1 forwards spawn points, lookAt and quality from config', () => {
  const source = readFileSync(scriptPath, 'utf8');
  assert.match(source, /-FactorySpawnPoints=/);
  assert.match(source, /-FactoryLookAt=/);
  assert.match(source, /cfg\.spawnPoints/);
  assert.match(source, /cfg\.instance\.lookAt/);
  assert.match(source, /cfg\.instance\.quality/);
});

test('coordinator parses spawn points and lookAt parameters', () => {
  const source = readFileSync(coordinatorPath, 'utf8');
  assert.match(source, /ParseSpawnPoints/);
  assert.match(source, /ParseLookAt/);
});
