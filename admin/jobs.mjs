// 单一作业锁：同一时刻只有一个 apply/rebuild；记录每步日志与最终状态。
export function createJobRunner(runScript) {
  let job = { id: 0, name: '', status: 'idle', log: [], error: '' };
  return {
    current: () => ({ ...job }),
    start(name, steps) {
      if (job.status === 'running') throw new Error('job already running');
      job = { id: job.id + 1, name, status: 'running', log: [], error: '' };
      const current = job;
      const onLine = (text) => { current.log.push(...String(text).split(/\r?\n/).filter(Boolean).slice(-200)); };
      (async () => {
        try {
          for (const step of steps) {
            current.log.push(`[${step.label}]`);
            await runScript(step.script, step.args || [], onLine);
          }
          current.status = 'ok';
        } catch (err) {
          current.status = 'fail';
          current.error = String(err.message || err);
          onLine('ERROR: ' + current.error);
        }
      })();
      return { id: current.id, name };
    }
  };
}
