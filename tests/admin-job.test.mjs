// 作业锁：顺序执行步骤、并发拒绝、失败状态与日志。
import test from 'node:test';
import assert from 'node:assert/strict';
import { createJobRunner } from '../admin/jobs.mjs';

const tick = () => new Promise((r) => setImmediate(r));

test('runs steps in order with a single-flight lock', async () => {
  const calls = [];
  const runner = createJobRunner(async (script, args, onLine) => { calls.push([script, ...args]); onLine('line'); });
  const job = runner.start('apply', [{ label: 'stop', script: 'stop-all.ps1', args: [] }, { label: 'start', script: 'start-instance.ps1', args: ['-Streams', '3'] }]);
  assert.throws(() => runner.start('apply', []), /job already running/);
  for (let i = 0; i < 20 && runner.current().status === 'running'; i++) await tick();
  assert.equal(runner.current().status, 'ok');
  assert.deepEqual(calls, [['stop-all.ps1'], ['start-instance.ps1', '-Streams', '3']]);
  assert.ok(runner.current().log.length >= 2);
  assert.equal(job.id, runner.current().id);
});

test('records failure with error message', async () => {
  const runner = createJobRunner(async () => { throw new Error('UAT failed'); });
  runner.start('rebuild', [{ label: 'package', script: 'package.ps1', args: [] }]);
  for (let i = 0; i < 20 && runner.current().status === 'running'; i++) await tick();
  assert.equal(runner.current().status, 'fail');
  assert.match(runner.current().error, /UAT failed/);
});
