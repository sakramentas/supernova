// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import test from 'node:test';

import { isIcoFile, largestIcon } from '../../src/pages/save-site/ico-file.js';

// An .ico file from [{ width, bits, data }].
const icoFile = icons => {
  const start = 6 + icons.length * 16;
  const file = Buffer.alloc(start);
  file.writeUInt16LE(1, 2);
  file.writeUInt16LE(icons.length, 4);
  let offset = start;
  icons.forEach(({ width, bits, data }, i) => {
    file.writeUInt8(width % 256, 6 + i * 16);
    file.writeUInt16LE(bits, 6 + i * 16 + 6);
    file.writeUInt32LE(data.length, 6 + i * 16 + 8);
    file.writeUInt32LE(offset, 6 + i * 16 + 12);
    offset += data.length;
  });
  const bytes = new Uint8Array(Buffer.concat([file, ...icons.map(icon => icon.data)]));
  return bytes.buffer;
};

// A bitmap as an .ico file holds it: header, palette, pixels, mask.
const bitmap = (width, height, bits, ...parts) => {
  const header = Buffer.alloc(40);
  header.writeUInt32LE(40, 0);
  header.writeInt32LE(width, 4);
  header.writeInt32LE(height * 2, 8);
  header.writeUInt16LE(1, 12);
  header.writeUInt16LE(bits, 14);
  return Buffer.concat([header, ...parts.map(part => Buffer.from(part))]);
};

const pixelsOf = bmp => {
  const view = new DataView(bmp);
  const count = view.getInt32(18, true) * view.getInt32(22, true);
  return Array.from({ length: count }, (_, i) =>
    view
      .getUint32(view.getUint32(10, true) + i * 4, true)
      .toString(16)
      .padStart(8, '0'),
  );
};

const png = Buffer.concat([Buffer.from([0x89, 0x50, 0x4e, 0x47]), Buffer.alloc(60, 7)]);

test('tells an .ico file from others', () => {
  assert.equal(isIcoFile(icoFile([{ width: 1, bits: 32, data: png }])), true);
  assert.equal(isIcoFile(new Uint8Array(png).buffer), false);
  assert.equal(isIcoFile(new ArrayBuffer(3)), false);
});

test('takes the largest icon, a PNG as it is', () => {
  const small = bitmap(1, 1, 32, [1, 2, 3, 255], [0, 0, 0, 0]);
  const file = icoFile([
    { width: 1, bits: 32, data: small },
    { width: 256, bits: 32, data: png },
  ]);
  assert.deepEqual(Buffer.from(largestIcon(file)), png);
});

test('32 bits with transparency', () => {
  const data = bitmap(2, 1, 32, [1, 2, 3, 128, 4, 5, 6, 255], [0, 0, 0, 0]);
  assert.deepEqual(pixelsOf(largestIcon(icoFile([{ width: 2, bits: 32, data }]))), [
    '80030201',
    'ff060504',
  ]);
});

test('32 bits without transparency use the mask', () => {
  const data = bitmap(2, 1, 32, [1, 2, 3, 0, 4, 5, 6, 0], [0x40, 0, 0, 0]);
  assert.deepEqual(pixelsOf(largestIcon(icoFile([{ width: 2, bits: 32, data }]))), [
    'ff030201',
    '00000000',
  ]);
});

test('24 bits, rows with padding', () => {
  const row = first => [first, 0, 0, 0, first, 0, 0, 0];
  const data = bitmap(2, 2, 24, row(1), row(2), Buffer.alloc(8));
  assert.deepEqual(pixelsOf(largestIcon(icoFile([{ width: 2, bits: 24, data }]))), [
    'ff000001',
    'ff000100',
    'ff000002',
    'ff000200',
  ]);
});

test('4 bits with a palette', () => {
  const palette = Buffer.alloc(16 * 4);
  palette.writeUInt32LE(0x112233, 5 * 4);
  palette.writeUInt32LE(0x445566, 15 * 4);
  const data = bitmap(3, 1, 4, palette, [0x5f, 0x50, 0, 0], [0, 0, 0, 0]);
  assert.deepEqual(pixelsOf(largestIcon(icoFile([{ width: 3, bits: 4, data }]))), [
    'ff112233',
    'ff445566',
    'ff112233',
  ]);
});

test('a damaged file gives nothing', () => {
  const cut = bitmap(16, 16, 32, [1, 2, 3]);
  assert.equal(largestIcon(icoFile([{ width: 16, bits: 32, data: cut }])), null);
});
