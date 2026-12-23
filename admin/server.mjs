// 开发机管理端：同源静态服务 + REST；只绑环回，脚本调用走白名单。
import { createServer } from 'node:http';
import { readFile, readdir, copyFile } from 'node:fs/promises';
import { spawn } from 'node:child_process';
import { join, extname, resolve, sep, basename } from 'node:path';
import { fileURLToPath } from 'node:url';
import { validateConfig, loadConfig, saveConfig } from './config.mjs';
import { createJobRunner } from './jobs.mjs';
import { writeCookConfig } from './ini.mjs';

const MIME = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.css': 'text/css; charset=utf-8', '.json': 'application/json; charset=utf-8', '.png': 'image/png', '.svg': 'image/svg+xml', '.jpg': 'image/jpeg', '.ico': 'image/x-icon' };
const ALLOWED_SCRIPTS = new Set(['package.ps1', 'start-instance.ps1', 'stop-all.ps1', 'start-server.ps1']);

// 默认脚本执行器：参数数组传给 powershell，不经 shell 拼接。
export function defaultRunScript(script, args, onLine = () => {}) {
  if (!ALLOWED_SCRIPTS.has(script)) return Promise.reject(new Error(`script not allowed: ${script}`));
  const root = resolve(fileURLToPath(new URL('..', import.meta.url)));
  const file = join(root, 'scripts', script);
  return new Promise((res, rej) => {
    const p = spawn('powershell.exe', ['-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', file, ...args], { cwd: root });
    p.stdout.on('data', (d) => onLine(String(d)));
    p.stderr.on('data', (d) => onLine(String(d)));
    p.on('error', rej);
    p.on('close', (code) => (code === 0 ? res() : rej(new Error(`${script} exited ${code}`))));
  });
}

const json = (res, code, body) => { const s = JSON.stringify(body); res.writeHead(code, { 'content-type': 'application/json; charset=utf-8', 'content-length': Buffer.byteLength(s) }); res.end(s); };

// 拼出同源 iframe 地址：官方 Config.ts 允许同 hostname 任意端口的 ?ss=。
export function playerUrl(cfg) {
  return `./player.html?StreamerId=${encodeURIComponent(cfg.admin.commandStream)}&ss=${encodeURIComponent(`ws://127.0.0.1:${cfg.server.playerPort}`)}`;
}

async function tail(path, wanted) {
  try {
    const text = await readFile(path, 'utf8');
    return text.split(/\r?\n/).filter((l) => wanted.test(l)).slice(-40);
  } catch { return []; }
}

// 地图候选来自 Content/Maps/*.umap，文件名即 UE 的 /Game/Maps/<名> 资产路径。
async function listMaps(mapsDir) {
  let names = [];
  try { names = (await readdir(mapsDir, { withFileTypes: true })).filter((d) => d.isFile() && d.name.endsWith('.umap')).map((d) => `/Game/Maps/${basename(d.name, '.umap')}`); } catch {}
  return names.sort();
}

// 产物路径由 package.ps1 成功后写入 Build/exe-path.txt；文件缺失时为空串。
async function productPath(exePathFile) {
  try { return (await readFile(exePathFile, 'utf8')).trim(); } catch { return ''; }
}

export function createAdminServer({ configPath, wwwDir, webDir, assetsDir, logsDir, port = 8090, runScript = defaultRunScript,
  gameIni = fileURLToPath(new URL('../Config/DefaultGame.ini', import.meta.url)),
  engineIni = fileURLToPath(new URL('../Config/DefaultEngine.ini', import.meta.url)),
  mapsDir = fileURLToPath(new URL('../Content/Maps', import.meta.url)),
  exePathFile = fileURLToPath(new URL('../Build/exe-path.txt', import.meta.url)) }) {
  const adminFiles = new Set(['admin.html', 'admin.js', 'admin.css', 'admin-commands.js']);
  // pending 覆盖写 cook 清单前的 await 窗口，避免双击时两个请求都进入文件系统改动。
  let pending = false;
  // script === '' 的步骤只做配置拷贝，其余步骤交给注入的白名单脚本执行器。
  const runner = createJobRunner(async (script, args, onLine) => {
    if (script === '') { await copyFile(configPath, join(wwwDir, 'sessions.json')); onLine('config copied'); return; }
    await runScript(script, args, onLine);
  });
  const jobConflict = () => runner.current().status === 'running' || pending;
  const server = createServer(async (req, res) => {
    try {
      const url = new URL(req.url, `http://127.0.0.1:${port}`);
      const origin = req.headers.origin;
      if (origin && !['http://127.0.0.1:' + port, 'http://localhost:' + port].includes(origin)) return json(res, 403, { ok: false, error: 'origin not allowed' });
      const p = url.pathname;
      if (p === '/api/config' && req.method === 'GET') return json(res, 200, await loadConfig(configPath));
      if (p === '/api/config' && req.method === 'PUT') {
        const body = JSON.parse(await readBody(req));
        const v = validateConfig(body);
        if (!v.ok) return json(res, 400, { ok: false, errors: v.errors });
        await saveConfig(configPath, body);
        return json(res, 200, { ok: true });
      }
      if (p === '/api/status' && req.method === 'GET') {
        const wanted = /\[FactoryCommand\]|\[FactoryMultiStream\]/;
        const lines = [...await tail(join(logsDir, 'instance.out.log'), wanted), ...await tail(join(logsDir, 'signalling.out.log'), wanted)];
        return json(res, 200, { lines, exePath: await productPath(exePathFile) });
      }
      if (p === '/api/assets' && req.method === 'GET') {
        const cfg = await loadConfig(configPath);
        let files = [];
        try { files = (await readdir(assetsDir, { withFileTypes: true })).filter((d) => d.isFile()).map((d) => d.name).sort(); } catch {}
        return json(res, 200, { files, dir: cfg.scene.assetsDir });
      }
      if (p === '/api/maps' && req.method === 'GET') return json(res, 200, { maps: await listMaps(mapsDir) });
      if (p === '/api/player-url' && req.method === 'GET') return json(res, 200, { url: playerUrl(await loadConfig(configPath)) });
      if (p === '/api/job' && req.method === 'GET') return json(res, 200, runner.current());
      if (p === '/api/apply' && req.method === 'POST') {
        if (jobConflict()) return json(res, 409, { ok: false, error: 'job already running' });
        // stop-all.ps1 连官方 wilbur 一起停；必须先恢复 8080/8888，UE streamer 才能注册。
        const job = runner.start('apply', [
          { label: 'copy config to www', script: '', args: [] },
          { label: 'stop', script: 'stop-all.ps1', args: [] },
          { label: 'start signalling', script: 'start-server.ps1', args: [] },
          { label: 'start', script: 'start-instance.ps1', args: [] }
        ]);
        return json(res, 202, { ok: true, job });
      }
      if (p === '/api/rebuild' && req.method === 'POST') {
        if (jobConflict()) return json(res, 409, { ok: false, error: 'job already running' });
        pending = true;
        try {
          const cfg = await loadConfig(configPath);
          await writeCookConfig({ gameIni, engineIni, maps: cfg.scene.maps, defaultMap: cfg.instance.map });
          // 与 /api/apply 同一尾部：打包后先重启信令，再启动 UE 实例。
          const job = runner.start('rebuild', [
            { label: 'package', script: 'package.ps1', args: ['-Config', 'Shipping', '-Map', cfg.scene.maps.join('+')] },
            { label: 'copy config to www', script: '', args: [] },
            { label: 'stop', script: 'stop-all.ps1', args: [] },
            { label: 'start signalling', script: 'start-server.ps1', args: [] },
            { label: 'start', script: 'start-instance.ps1', args: [] }
          ]);
          return json(res, 202, { ok: true, job });
        } finally { pending = false; }
      }
      // 静态：admin 资源来自 webDir，其余来自官方 www/（只读）；禁止路径穿越。
      const name = decodeURIComponent(p.replace(/^\//, ''));
      if (name.includes('..') || name.includes('/') && !adminFiles.has(name) && !name.startsWith('css/') && !name.startsWith('images/')) return json(res, 400, { error: 'bad path' });
      const base = adminFiles.has(name) ? webDir : wwwDir;
      const file = resolve(base, name);
      if (!file.startsWith(resolve(base) + sep) && file !== resolve(base)) return json(res, 400, { error: 'bad path' });
      let data;
      try {
        data = await readFile(file);
      } catch (err) {
        // 静态资源不存在返回 404；其他异常交给通用分支返回 500。
        if (err && err.code === 'ENOENT') return json(res, 404, { error: 'not found' });
        throw err;
      }
      res.writeHead(200, { 'content-type': MIME[extname(file)] || 'application/octet-stream' });
      return res.end(data);
    } catch (err) {
      return json(res, err instanceof SyntaxError ? 400 : 500, { ok: false, error: String(err.message || err) });
    }
  });
  server.runScript = runScript;
  return server;
}

function readBody(req) {
  return new Promise((res, rej) => { let s = ''; req.on('data', (d) => { s += d; }); req.on('end', () => res(s)); req.on('error', rej); });
}

// 直接运行时才监听；测试用 createAdminServer 自行 listen(0)。
if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const root = resolve(fileURLToPath(new URL('..', import.meta.url)));
  const configPath = join(root, 'Config', 'sessions.json');
  loadConfig(configPath).then((cfg) => {
    // 端口唯一来源是 Config/sessions.json；start-admin.ps1 不提供 -Port 覆盖。
    const port = cfg.admin.port;
    const server = createAdminServer({
      configPath,
      wwwDir: join(root, 'third_party', 'PixelStreamingInfrastructure', 'SignallingWebServer', 'www'),
      webDir: join(root, 'web'), assetsDir: join(root, 'Content', 'Assets'),
      logsDir: join(root, 'logs'), port
    });
    server.listen(port, '127.0.0.1', () => console.log(`admin server on http://127.0.0.1:${port}/admin.html`));
  }).catch((e) => { console.error('ERROR: ' + e.message); process.exit(1); });
}
