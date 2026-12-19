import test from 'node:test';
import assert from 'node:assert/strict';

// Conformance fixtures for PixelStreamingInfrastructure UE5.8
// Frontend/library/src/UeInstanceMessage/{StreamMessageController,SendMessageController}.ts
// (first byte = message id, all numeric fields little-endian).
const MESSAGE = {
  KeyDown: 60,
  KeyUp: 61,
  KeyPress: 62,
  MouseDown: 72,
  MouseUp: 73,
  MouseMove: 74,
  MouseWheel: 75,
  MouseDouble: 76
};

function encode(id, fields) {
  const view = new DataView(new ArrayBuffer(1 + fields.reduce((n, [, size]) => n + size, 0)));
  view.setUint8(0, id);
  let offset = 1;
  for (const [value, size] of fields) {
    if (size === 1) view.setUint8(offset, value);
    else if (size === 2 && Number.isInteger(value) && value < 0) view.setInt16(offset, value, true);
    else view.setUint16(offset, value, true);
    offset += size;
  }
  return new Uint8Array(view.buffer);
}

// Mirrors FactoryStreamActor.cpp handlers: read only the fields each message carries.
function decode(bytes) {
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const id = view.getUint8(0);
  const u8 = (o) => view.getUint8(o);
  const u16 = (o) => view.getUint16(o, true);
  const i16 = (o) => view.getInt16(o, true);
  switch (id) {
    case MESSAGE.KeyDown:
      if (bytes.length < 3) return null;
      return { type: 'KeyDown', keyCode: u8(1), isRepeat: u8(2) };
    case MESSAGE.KeyUp:
      if (bytes.length < 2) return null;
      return { type: 'KeyUp', keyCode: u8(1) };
    case MESSAGE.KeyPress:
      if (bytes.length < 3) return null;
      return { type: 'KeyPress', charCode: u16(1) };
    case MESSAGE.MouseMove:
      if (bytes.length < 9) return null;
      return { type: 'MouseMove', x: u16(1), y: u16(3), deltaX: i16(5), deltaY: i16(7) };
    case MESSAGE.MouseWheel:
      if (bytes.length < 7) return null;
      return { type: 'MouseWheel', delta: i16(1), x: u16(3), y: u16(5) };
    default:
      return null;
  }
}

test('KeyDown (60) decodes keyCode + isRepeat as two uint8', () => {
  assert.deepEqual(decode(encode(MESSAGE.KeyDown, [[87, 1], [1, 1]])), {
    type: 'KeyDown', keyCode: 87, isRepeat: 1
  });
});

test('KeyUp (61) decodes a single uint8', () => {
  assert.deepEqual(decode(encode(MESSAGE.KeyUp, [[87, 1]])), { type: 'KeyUp', keyCode: 87 });
});

test('MouseMove (74) decodes uint16 coords and signed int16 deltas (little-endian)', () => {
  const bytes = encode(MESSAGE.MouseMove, [[32768, 2], [1000, 2], [-12, 2], [25, 2]]);
  assert.deepEqual(decode(bytes), { type: 'MouseMove', x: 32768, y: 1000, deltaX: -12, deltaY: 25 });
  // A big-endian read would produce 128 for deltaX; assert the signed little-endian order.
  assert.equal(new DataView(bytes.buffer).getInt16(5, true), -12);
});

test('MouseWheel (75) keeps negative wheel delta', () => {
  assert.deepEqual(decode(encode(MESSAGE.MouseWheel, [[-120, 2], [640, 2], [360, 2]])), {
    type: 'MouseWheel', delta: -120, x: 640, y: 360
  });
});

test('truncated or unknown messages are ignored, never misparsed', () => {
  assert.equal(decode(new Uint8Array([MESSAGE.MouseMove, 1, 2])), null);
  assert.equal(decode(new Uint8Array([MESSAGE.KeyDown, 87])), null);
  assert.equal(decode(new Uint8Array([255])), null);
});
