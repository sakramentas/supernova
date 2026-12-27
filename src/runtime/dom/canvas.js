// SPDX-License-Identifier: MIT
// The native surface is retained across page snapshots. Only a new backing store changes layout.
import { native } from '../native.js';
import { decodedSource } from '../page/images.js';
import { markChanged } from '../page/changes.js';
import { createDomException } from '../platform/dom-exception.js';
import { defineMembers } from './define.js';

const contexts = new WeakMap();
const states = new WeakMap();
let lastId = 0;
const release = new FinalizationRegistry(id => native.canvas(id, 'release', [], '', null, 1, 1));

const positive = value => {
  const size = Math.trunc(Number(value));
  if (!(size > 0 && size <= 4096))
    throw createDomException('IndexSizeError', 'Invalid pixel dimension');
  return size;
};
export class ImageData {
  constructor(data, width, height) {
    const supplied = data instanceof Uint8ClampedArray;
    if (!supplied) {
      height = width;
      width = data;
    }
    this.width = positive(width);
    this.height = positive(height ?? data.length / (4 * this.width));
    const length = 4 * this.width * this.height;
    if (length > 4 * 1024 * 1024 || (supplied && data.length !== length))
      throw createDomException('IndexSizeError', 'Invalid pixel data length');
    this.data = supplied ? data : new Uint8ClampedArray(length);
    this.colorSpace = 'srgb';
  }
}

const defaults = () => ({
  fillStyle: '#000000',
  strokeStyle: '#000000',
  globalAlpha: 1,
  lineWidth: 1,
  font: '10px sans-serif',
  textAlign: 'start',
  textBaseline: 'alphabetic',
});
const allocate = state => {
  const { width, height } = state.canvas;
  if (state.width === width && state.height === height) return state.active;
  state.width = width;
  state.height = height;
  state.stack = [];
  state.style = defaults();
  state.active = native.canvas(state.id, 'reset', [width, height], '', null, 1, 1);
  if (!state.active) native.canvas(state.id, 'release', [], '', null, 1, 1);
  return state.active;
};

const issue = (ctx, op, values = [], bytes = null, source = '') => {
  const state = states.get(ctx);
  if (!allocate(state)) return false;
  const style = state.style;
  return native.canvas(
    state.id,
    op,
    values,
    op.startsWith('stroke') ? style.strokeStyle : style.fillStyle,
    bytes,
    style.globalAlpha,
    style.lineWidth,
    source,
  );
};

const fontArgs = font => {
  const size = +(/([0-9]+)(?:[.][0-9]+)?px/.exec(font)?.[1] || 10);
  return [Math.min(256, size), +/bold|[6-9]00/.test(font)];
};
const drawText = (ctx, op, text, x, y) => {
  const metrics = ctx.measureText(text);
  if (ctx.textAlign === 'center') x -= metrics.width / 2;
  if (ctx.textAlign === 'right' || ctx.textAlign === 'end') x -= metrics.width;
  if (ctx.textBaseline === 'top') y += metrics.actualBoundingBoxAscent;
  if (ctx.textBaseline === 'bottom') y -= metrics.actualBoundingBoxDescent;
  if (ctx.textBaseline === 'middle')
    y += (metrics.actualBoundingBoxAscent - metrics.actualBoundingBoxDescent) / 2;
  issue(ctx, op, [x, y, ...fontArgs(ctx.font)], null, String(text));
};

class CanvasRenderingContext2D {
  get canvas() {
    return states.get(this).canvas;
  }
  beginPath() {
    issue(this, 'begin');
  }
  moveTo(x, y) {
    issue(this, 'move', [x, y]);
  }
  lineTo(x, y) {
    issue(this, 'line', [x, y]);
  }
  closePath() {
    issue(this, 'close');
  }
  rect(x, y, w, h) {
    issue(this, 'rect', [x, y, w, h]);
  }
  arc(x, y, r, start, end, ccw = false) {
    issue(this, 'arc', [x, y, r, start, end, +ccw]);
  }
  quadraticCurveTo(...args) {
    issue(this, 'quad', args);
  }
  bezierCurveTo(...args) {
    issue(this, 'cubic', args);
  }
  fill() {
    issue(this, 'fill');
  }
  stroke() {
    issue(this, 'stroke');
  }
  clip() {
    issue(this, 'clip');
  }
  fillRect(x, y, w, h) {
    issue(this, 'fillRect', [x, y, w, h]);
  }
  strokeRect(x, y, w, h) {
    issue(this, 'strokeRect', [x, y, w, h]);
  }
  clearRect(x, y, w, h) {
    issue(this, 'clear', [x, y, w, h]);
  }
  setTransform(a = 1, b = 0, c = 0, d = 1, e = 0, f = 0) {
    issue(this, 'set', [a, b, c, d, e, f]);
  }
  resetTransform() {
    this.setTransform();
  }
  transform(a, b, c, d, e, f) {
    issue(this, 'transform', [a, b, c, d, e, f]);
  }
  translate(x, y) {
    this.transform(1, 0, 0, 1, x, y);
  }
  scale(x, y) {
    this.transform(x, 0, 0, y, 0, 0);
  }
  rotate(angle) {
    const c = Math.cos(angle),
      s = Math.sin(angle);
    this.transform(c, s, -s, c, 0, 0);
  }
  save() {
    const state = states.get(this);
    if (issue(this, 'save')) state.stack.push({ ...state.style });
  }
  restore() {
    const state = states.get(this);
    if (issue(this, 'restore')) state.style = state.stack.pop();
  }
  measureText(text) {
    const [width, ascent, descent] = native.measureText(String(text), ...fontArgs(this.font)) || [
      0, 0, 0,
    ];
    return {
      width,
      actualBoundingBoxAscent: ascent,
      actualBoundingBoxDescent: descent,
      actualBoundingBoxLeft: 0,
      actualBoundingBoxRight: width,
    };
  }
  fillText(text, x, y) {
    drawText(this, 'fillText', text, x, y);
  }
  strokeText(text, x, y) {
    drawText(this, 'strokeText', text, x, y);
  }
  drawImage(image, ...coords) {
    const id = contexts.has(image) ? canvasId(image) : 0;
    const source = id ? 'canvas:' + id : decodedSource(image);
    if (!source) return;
    const w = id ? image.width : image.naturalWidth;
    const h = id ? image.height : image.naturalHeight;
    if (coords.length === 2) coords.push(w, h);
    if (coords.length === 4) coords.unshift(0, 0, w, h);
    if (coords.length !== 8) throw new TypeError('Expected 3, 5 or 9 arguments');
    issue(this, 'copy', coords, null, source);
  }
  createImageData(w, h) {
    return w instanceof ImageData ? new ImageData(w.width, w.height) : new ImageData(w, h);
  }
  getImageData(x, y, w, h) {
    const image = new ImageData(w, h);
    if (!issue(this, 'read', [x, y, image.width, image.height], image.data.buffer))
      throw createDomException('SecurityError', 'Pixel access is unavailable');
    return image;
  }
  putImageData(image, x, y) {
    if (!(image instanceof ImageData)) throw new TypeError('Expected ImageData');
    const { data, width, height } = image;
    const pixels = data.byteLength === data.buffer.byteLength ? data.buffer : data.slice().buffer;
    issue(this, 'write', [x, y, width, height], pixels);
  }
}

for (const key of Object.keys(defaults())) {
  Object.defineProperty(CanvasRenderingContext2D.prototype, key, {
    get() {
      return states.get(this).style[key];
    },
    set(value) {
      const state = states.get(this);
      allocate(state);
      if (key === 'globalAlpha' && !(value >= 0 && value <= 1)) return;
      if (key === 'lineWidth' && !(value > 0 && value <= 1024)) return;
      state.style[key] =
        key === 'lineWidth' || key === 'globalAlpha' ? Number(value) : String(value);
    },
  });
}

export const canvasId = canvas => {
  const state = contexts.get(canvas);
  return state && allocate(state) ? state.id : 0;
};

export const installCanvas = () => {
  globalThis.ImageData = ImageData;
  globalThis.CanvasRenderingContext2D = CanvasRenderingContext2D;
  const prototype = globalThis.HTMLCanvasElement.prototype;
  for (const [key, fallback] of [
    ['width', 300],
    ['height', 150],
  ]) {
    Object.defineProperty(prototype, key, {
      configurable: true,
      get() {
        const value = parseInt(this.getAttribute(key), 10);
        return value >= 0 ? value : fallback;
      },
      set(value) {
        this.setAttribute(key, String(value));
        const state = contexts.get(this);
        if (state) {
          state.width = null;
          allocate(state);
        }
      },
    });
  }
  defineMembers(prototype, {
    getContext(type) {
      if (type !== '2d') return null;
      if (contexts.has(this)) return contexts.get(this).ctx;
      const state = { id: ++lastId, canvas: this, ctx: new CanvasRenderingContext2D() };
      if (!allocate(state)) return null;
      contexts.set(this, state);
      states.set(state.ctx, state);
      release.register(this, state.id);
      if (this.isConnected) markChanged();
      return state.ctx;
    },
  });
};
