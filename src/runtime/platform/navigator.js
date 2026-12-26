// SPDX-License-Identifier: MIT
import { getLanguage, getLanguages } from './locale.js';

/** The host sends "Mozilla/" and the same words with its requests (src/host/app.c). */
const APP_VERSION = `5.0 (Windows CE 7; ARM) Supernova/${SUPERNOVA_VERSION}`;

export const navigator = {
  userAgent: 'Mozilla/' + APP_VERSION,
  appVersion: APP_VERSION,
  appName: 'Netscape',
  appCodeName: 'Mozilla',
  product: 'Gecko',
  vendor: '',
  platform: 'WinCE',
  get language() {
    return getLanguage();
  },
  get languages() {
    return getLanguages();
  },
  cookieEnabled: true,
  webdriver: false,
  onLine: true,
  maxTouchPoints: 1,
  hardwareConcurrency: 1,
  sendBeacon: () => false,
};

/** The screen of the head unit (SCREEN_W and SCREEN_H in src/host/host.h) */
export const screen = {
  width: 768,
  height: 1024,
  availWidth: 768,
  availHeight: 1024,
  orientation: { type: 'portrait-primary', addEventListener() {} },
};
