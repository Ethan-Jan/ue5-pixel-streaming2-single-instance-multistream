// 后管命令构造：官方前端 emitCommand 走 Command=51 [string]；此处只产出白名单 JSON。
export const COMMANDS = Object.freeze({
  SET_CAMERA: 'setCamera',
  RESET_CAMERA: 'resetCamera',
  SET_QUALITY: 'setQuality',
  SET_SCENE_VISIBLE: 'setSceneVisible'
});

// 与 Source/FactoryCloud/FactoryScene.cpp 实际打上的分组 tag 一致；UE 侧拒绝枚举外的值。
export const SCENE_TAGS = Object.freeze(['Ground', 'Building', 'Tank', 'Machine', 'Conveyor']);

// 三维向量必须是三个有限数字，避免把非法坐标送进 UE 侧。
const isVec3 = (v) => Array.isArray(v) && v.length === 3 && v.every((n) => typeof n === 'number' && Number.isFinite(n));

// 按白名单名逐字段校验并构造命令对象；保留字 ConsoleCommand 一律拒绝。
export function buildCommand(name, payload = {}) {
  if (!Object.values(COMMANDS).includes(name)) throw new Error(`unknown command: ${name}`);
  if (Object.prototype.hasOwnProperty.call(payload, 'ConsoleCommand')) throw new Error('ConsoleCommand is reserved and must not be sent');
  switch (name) {
    case COMMANDS.SET_CAMERA: {
      const { streamId, location, rotation, fov } = payload;
      if (typeof streamId !== 'string' || !isVec3(location) || !isVec3(rotation)) throw new Error('setCamera needs streamId, location, rotation');
      const cmd = { cmd: name, streamId, location, rotation };
      if (fov !== undefined) {
        if (typeof fov !== 'number' || !Number.isFinite(fov) || fov < 10 || fov > 170) throw new Error('fov');
        cmd.fov = fov;
      }
      return cmd;
    }
    case COMMANDS.RESET_CAMERA:
      if (typeof payload.streamId !== 'string') throw new Error('resetCamera needs streamId');
      return { cmd: name, streamId: payload.streamId };
    case COMMANDS.SET_QUALITY:
      if (!['Low', 'Medium'].includes(payload.quality)) throw new Error('quality must be Low or Medium');
      return { cmd: name, quality: payload.quality };
    case COMMANDS.SET_SCENE_VISIBLE:
      if (!SCENE_TAGS.includes(payload.tag) || typeof payload.visible !== 'boolean') throw new Error('setSceneVisible needs known tag and visible');
      return { cmd: name, tag: payload.tag, visible: payload.visible };
  }
}

// emitCommand 在 DataChannel 未开时返回 false；轮询重试，绝不假装成功。
export async function sendCommand(getStream, command, { retries = 10, delayMs = 500 } = {}) {
  for (let i = 0; i < retries; i++) {
    const stream = getStream();
    if (stream && typeof stream.emitCommand === 'function' && stream.emitCommand(command) !== false) return true;
    if (delayMs) await new Promise((r) => setTimeout(r, delayMs));
  }
  return false;
}
