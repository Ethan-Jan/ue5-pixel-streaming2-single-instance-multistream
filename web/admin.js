// 后管 UI 接线：同源 iframe 调官方 emitCommand，REST 管配置与作业。
import { COMMANDS, buildCommand, sendCommand } from './admin-commands.js';

const $ = (id) => document.getElementById(id);
let cfg = null;

const api = async (path, options) => {
  const r = await fetch(path, options);
  const body = await r.json();
  if (!r.ok) throw new Error(body.errors ? body.errors.join(', ') : (body.error || r.statusText));
  return body;
};

function stream() {
  // 同源 iframe 里官方 player.ts 把 PixelStreaming 实例挂到 window.pixelStreaming。
  return $('preview').contentWindow && $('preview').contentWindow.pixelStreaming;
}

async function command(name, payload) {
  const ok = await sendCommand(stream, buildCommand(name, payload));
  $('conn').textContent = ok ? '已连接' : '未连接';
  if (!ok) throw new Error('DataChannel 未连接，命令未送达');
  await refreshStatus();
}

function vec(idX, idY, idZ) { return [Number($(idX).value), Number($(idY).value), Number($(idZ).value)]; }

async function refreshStatus() {
  try {
    const status = await api('/api/status');
    // 产物路径来自 /api/status 的 exePath，状态区与专用元素同步展示。
    const exePath = status.exePath || '（暂无产物）';
    $('product').textContent = exePath;
    $('status').textContent = `产物路径: ${exePath}\n` + status.lines.slice(-20).join('\n');
  } catch (e) { $('status').textContent = String(e); }
  try { $('job').textContent = JSON.stringify(await api('/api/job'), null, 2); } catch (e) { $('job').textContent = String(e); }
}

function collectConfig() {
  const next = JSON.parse(JSON.stringify(cfg));
  // 静态项需重启：把表单值写回 instance，其余字段仍靠深拷贝保留。
  next.instance.streams = Number($('streams').value);
  next.instance.width = Number($('resX').value);
  next.instance.height = Number($('resY').value);
  next.instance.fps = Number($('fps').value);
  next.instance.map = $('defaultMap').value;
  next.instance.quality = $('quality').value;
  next.spawnPoints = $('spawnPoints').value.split(/\r?\n/).filter(Boolean).map((line) => {
    const [x, y, z] = line.split(',').map(Number);
    return { x, y, z };
  });
  next.scene.maps = [...$('maps').querySelectorAll('input:checked')].map((box) => box.value);
  return next;
}

async function init() {
  cfg = await api('/api/config');
  for (const s of cfg.streams) {
    const option = document.createElement('option');
    option.value = s.id;
    option.textContent = `${s.name} (${s.id})`;
    $('streamId').appendChild(option);
  }
  $('quality').value = cfg.instance.quality;
  $('streams').value = cfg.instance.streams;
  $('resX').value = cfg.instance.width;
  $('resY').value = cfg.instance.height;
  $('fps').value = cfg.instance.fps;
  $('defaultMap').value = cfg.instance.map;
  $('spawnPoints').value = cfg.spawnPoints.map((p) => `${p.x},${p.y},${p.z}`).join('\n');
  // 候选项取 /api/maps 与已配置清单的并集，避免丢掉尚未落地 .umap 的配置项。
  const available = [...new Set([...(await api('/api/maps')).maps, ...cfg.scene.maps])].sort();
  $('maps').replaceChildren();
  for (const map of available) {
    const label = document.createElement('label');
    const box = document.createElement('input');
    box.type = 'checkbox';
    box.value = map;
    box.checked = cfg.scene.maps.includes(map);
    label.append(box, document.createTextNode(' ' + map));
    $('maps').appendChild(label);
  }
  $('preview').src = (await api('/api/player-url')).url;
  const assets = await api('/api/assets');
  $('assets').replaceChildren();
  for (const name of (assets.files.length ? assets.files : ['（Content/Assets 为空）'])) {
    const li = document.createElement('li');
    li.textContent = name;
    $('assets').appendChild(li);
  }
  await refreshStatus();
  setInterval(refreshStatus, 3000);
}

$('applyCamera').onclick = () => command(COMMANDS.SET_CAMERA, {
  streamId: $('streamId').value, location: vec('locX', 'locY', 'locZ'),
  rotation: [Number($('pitch').value), Number($('yaw').value), 0], fov: Number($('fov').value)
}).catch((e) => { $('status').textContent = String(e); });
$('resetCamera').onclick = () => command(COMMANDS.RESET_CAMERA, { streamId: $('streamId').value }).catch((e) => { $('status').textContent = String(e); });
$('applyQuality').onclick = () => command(COMMANDS.SET_QUALITY, { quality: $('quality').value }).catch((e) => { $('status').textContent = String(e); });
$('applyScene').onclick = () => command(COMMANDS.SET_SCENE_VISIBLE, { tag: $('tag').value, visible: $('visible').checked }).catch((e) => { $('status').textContent = String(e); });
$('applyConfig').onclick = async () => {
  try { await api('/api/config', { method: 'PUT', headers: { 'content-type': 'application/json' }, body: JSON.stringify(collectConfig()) }); await api('/api/apply', { method: 'POST' }); cfg = collectConfig(); await refreshStatus(); }
  catch (e) { $('status').textContent = String(e); }
};
$('rebuild').onclick = async () => {
  try { await api('/api/config', { method: 'PUT', headers: { 'content-type': 'application/json' }, body: JSON.stringify(collectConfig()) }); await api('/api/rebuild', { method: 'POST' }); await refreshStatus(); }
  catch (e) { $('status').textContent = String(e); }
};

init().catch((e) => { $('status').textContent = '初始化失败: ' + e; });
