// SPDX-License-Identifier: MIT
//
// Reads favicon.ico. Such a file holds the same icon in several sizes, each as a PNG file or, in
// the older way, as a Windows bitmap without its file header and with a separate mask that says
// which pixels are transparent. The image decoder of the engine knows PNG and BMP, not ICO.

const DIRECTORY_START = 6;
const ENTRY_SIZE = 16;
const PNG_SIGNATURE = 0x89504e47;
const V4_HEADER_SIZE = 108; // the first version of this header that knows transparency
const BMP_HEADERS_SIZE = 14 + V4_HEADER_SIZE;
const BITFIELDS = 3;

export const isIcoFile = file =>
  file.byteLength >= DIRECTORY_START + ENTRY_SIZE &&
  new DataView(file).getUint32(0, true) === 0x10000;

// The icons in the file: { width, bitsPerPixel, data: DataView }.
const readDirectory = file => {
  const view = new DataView(file);
  const icons = [];
  for (let i = 0; i < view.getUint16(4, true); i++) {
    const entry = DIRECTORY_START + i * ENTRY_SIZE;
    if (entry + ENTRY_SIZE > file.byteLength) break;
    const size = view.getUint32(entry + 8, true);
    const start = view.getUint32(entry + 12, true);
    if (size < 40 || start + size > file.byteLength) continue;
    icons.push({
      width: view.getUint8(entry) || 256,
      bitsPerPixel: view.getUint16(entry + 6, true),
      data: new DataView(file, start, size),
    });
  }
  return icons;
};

// Rows of a bitmap end at a multiple of four bytes.
const bytesPerRow = (width, bitsPerPixel) => ((width * bitsPerPixel + 31) >> 5) * 4;

const writeBmpHeaders = (view, width, height) => {
  view.setUint16(0, 0x424d); // "BM"
  view.setUint32(2, view.byteLength, true);
  view.setUint32(10, BMP_HEADERS_SIZE, true);
  view.setUint32(14, V4_HEADER_SIZE, true);
  view.setInt32(18, width, true);
  view.setInt32(22, height, true);
  view.setUint16(26, 1, true);
  view.setUint16(28, 32, true);
  view.setUint32(30, BITFIELDS, true);
  view.setUint32(54, 0x00ff0000, true); // where red, green, blue and alpha are
  view.setUint32(58, 0x0000ff00, true);
  view.setUint32(62, 0x000000ff, true);
  view.setUint32(66, 0xff000000, true);
};

// The old kind as a BMP file with 32 bits per pixel, or null if it cannot be read.
const toBmpFile = data => {
  const headerSize = data.getUint32(0, true);
  const width = data.getInt32(4, true);
  const height = data.getInt32(8, true) / 2; // counts the mask too
  const bits = data.getUint16(14, true);
  if (width < 1 || width > 256 || height < 1 || height > 256) return null;
  if (![1, 4, 8, 24, 32].includes(bits)) return null;

  const paletteLength = bits > 8 ? 0 : data.getUint32(32, true) || 1 << bits;
  const palette = headerSize;
  const pixels = palette + paletteLength * 4;
  const rowSize = bytesPerRow(width, bits);
  const mask = pixels + rowSize * height;
  const maskRowSize = bytesPerRow(width, 1);
  const hasMask = mask + maskRowSize * height <= data.byteLength;
  if (mask > data.byteLength) return null;

  const colourAt = (x, row) => {
    if (bits === 32) return data.getUint32(row + x * 4, true);
    if (bits === 24)
      return data.getUint16(row + x * 3, true) | (data.getUint8(row + x * 3 + 2) << 16);
    const byte = data.getUint8(row + ((x * bits) >> 3));
    const index = (byte >> (8 - bits - ((x * bits) & 7))) & ((1 << bits) - 1);
    return index < paletteLength ? data.getUint32(palette + index * 4, true) : 0;
  };
  const isHidden = (x, y) =>
    hasMask && (data.getUint8(mask + y * maskRowSize + (x >> 3)) >> (7 - (x & 7))) & 1;

  const bmp = new DataView(new ArrayBuffer(BMP_HEADERS_SIZE + width * height * 4));
  writeBmpHeaders(bmp, width, height);
  let hasAlpha = false;
  for (let y = 0; bits === 32 && y < height; y++) {
    for (let x = 0; x < width; x++)
      hasAlpha ||= data.getUint8(pixels + y * rowSize + x * 4 + 3) > 0;
  }
  for (let y = 0; y < height; y++) {
    for (let x = 0; x < width; x++) {
      let colour = colourAt(x, pixels + y * rowSize);
      if (!hasAlpha) colour = isHidden(x, y) ? 0 : colour | 0xff000000;
      bmp.setUint32(BMP_HEADERS_SIZE + (y * width + x) * 4, colour >>> 0, true);
    }
  }
  return bmp.buffer;
};

// The largest icon of the file as a PNG or BMP file, or null if there is none.
export const largestIcon = file => {
  const icons = readDirectory(file).sort(
    (a, b) => b.width - a.width || b.bitsPerPixel - a.bitsPerPixel,
  );
  for (const { data } of icons) {
    const isPng = data.getUint32(0) === PNG_SIGNATURE;
    const picture = isPng
      ? data.buffer.slice(data.byteOffset, data.byteOffset + data.byteLength)
      : toBmpFile(data);
    if (picture) return picture;
  }
  return null;
};
