// 配置模型：严格校验后原子写回，保持 2 空格缩进；JSON 不支持注释，字段说明见 README。
import { readFile, writeFile, rename } from 'node:fs/promises';

const TOP_LEVEL = ['server', 'admin', 'instance', 'spawnPoints', 'scene', 'streams'];
const ID_RE = /^[A-Za-z0-9_-]+$/;
const MAP_RE = /^\/Game\/[A-Za-z0-9_/]+$/;

// 与 UE 侧协调器缺省出生点一致的 8 个预设位置（单位 cm）。
export const DEFAULT_SPAWN_POINTS = [
  { x: -2600, y: -3400, z: 1500 }, { x: 0, y: -3800, z: 1300 },
  { x: 2600, y: -3400, z: 1500 }, { x: -3400, y: 0, z: 1200 },
  { x: 3400, y: 0, z: 1200 }, { x: -2600, y: 3400, z: 1500 },
  { x: 0, y: 3800, z: 1300 }, { x: 2600, y: 3400, z: 1500 }
];

const isInt = (v, lo, hi) => Number.isInteger(v) && v >= lo && v <= hi;
const isNum = (v) => typeof v === 'number' && Number.isFinite(v);
const isMap = (v) => typeof v === 'string' && MAP_RE.test(v);

export function validateConfig(cfg) {
  const errors = [];
  const e = (m) => errors.push(m);
  if (!cfg || typeof cfg !== 'object' || Array.isArray(cfg)) return { ok: false, errors: ['config must be an object'] };
  for (const k of Object.keys(cfg)) if (!TOP_LEVEL.includes(k)) e(`unknown top-level field: ${k}`);
  if (!cfg.server || !isInt(cfg.server.playerPort, 1, 65535)) e('server.playerPort');
  if (!cfg.server || !isInt(cfg.server.streamerPort, 1, 65535)) e('server.streamerPort');
  if (!cfg.admin || !isInt(cfg.admin.port, 1, 65535)) e('admin.port');
  const i = cfg.instance;
  if (!i || !isInt(i.streams, 1, 8)) e('instance.streams');
  if (!i || !isInt(i.width, 320, 3840)) e('instance.width');
  if (!i || !isInt(i.height, 240, 2160)) e('instance.height');
  if (!i || !isInt(i.fps, 1, 120)) e('instance.fps');
  if (!i || !['Low', 'Medium'].includes(i.quality)) e('instance.quality');
  if (!i || !isMap(i.map)) e('instance.map');
  if (!i || !Array.isArray(i.lookAt) || i.lookAt.length !== 3 || !i.lookAt.every(isNum)) e('instance.lookAt');
  const streams = cfg.streams;
  if (!Array.isArray(streams) || streams.length < 1) e('streams[]');
  else {
    const ids = streams.map((s) => s && s.id);
    if (ids.some((id) => typeof id !== 'string' || !ID_RE.test(id))) e('streams[].id');
    if (new Set(ids).size !== ids.length) e('streams[].id duplicate');
    if (streams.some((s) => !s || typeof s.name !== 'string' || typeof s.description !== 'string')) e('streams[].name/description');
  }
  if (!cfg.admin || !Array.isArray(streams) || !streams.some((s) => s && s.id === cfg.admin.commandStream)) e('admin.commandStream');
  if (!Array.isArray(cfg.spawnPoints) || cfg.spawnPoints.length < (i?.streams ?? 1)) e('spawnPoints');
  else if (cfg.spawnPoints.some((p) => !p || ![p.x, p.y, p.z].every(isNum))) e('spawnPoints finite x/y/z');
  const sc = cfg.scene;
  if (!sc || typeof sc.assetsDir !== 'string' || !sc.assetsDir.startsWith('Content/')) e('scene.assetsDir');
  if (!sc || !Array.isArray(sc.maps) || sc.maps.length === 0 || !sc.maps.every(isMap)) e('scene.maps');
  if (i && isMap(i.map) && sc && Array.isArray(sc.maps) && !sc.maps.includes(i.map)) e('scene.maps must include instance.map');
  return { ok: errors.length === 0, errors };
}

export async function loadConfig(path) {
  return JSON.parse(await readFile(path, 'utf8'));
}

export async function saveConfig(path, cfg) {
  const { ok, errors } = validateConfig(cfg);
  if (!ok) throw new Error(`invalid config: ${errors.join(', ')}`);
  const tmp = `${path}.tmp`;
  await writeFile(tmp, JSON.stringify(cfg, null, 2) + '\n', 'utf8');
  await rename(tmp, path);
}
