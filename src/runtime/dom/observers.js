// SPDX-License-Identifier: MIT
//
// IntersectionObserver and ResizeObserver tell each element once and never again: everything is
// visible at once and nothing changes its size. That is enough for pages that load pictures when
// they come into view. MutationObserver is linkedom's.
import { runLater } from '../platform/timers.js';
import { boundsOf } from './geometry.js';

export class IntersectionObserver {
  constructor(callback) {
    this._callback = callback;
  }

  observe(target) {
    runLater(() => {
      const entry = {
        isIntersecting: true,
        intersectionRatio: 1,
        target,
        boundingClientRect: boundsOf(target),
      };
      this._callback([entry], this);
    });
  }

  unobserve() {}

  disconnect() {}

  takeRecords() {
    return [];
  }
}

export class ResizeObserver {
  constructor(callback) {
    this._callback = callback;
  }

  observe(target) {
    runLater(() => {
      const contentRect = boundsOf(target);
      const size = { inlineSize: contentRect.width, blockSize: contentRect.height };
      this._callback([{ target, contentRect, borderBoxSize: [size] }], this);
    });
  }

  unobserve() {}

  disconnect() {}
}
