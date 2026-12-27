// SPDX-License-Identifier: MIT
import { native } from '../native.js';
import { getLanguage, getLanguages } from './locale.js';

/** The host sends the same words with its requests (src/abi/user_agent.h). */
const USER_AGENT = native.userAgent();

const isDesktopSite = !/Mobile/.test(USER_AGENT);

export const navigator = {
  userAgent: USER_AGENT,
  appVersion: USER_AGENT.slice('Mozilla/'.length),
  appName: 'Netscape',
  appCodeName: 'Mozilla',
  product: 'Gecko',
  vendor: '',
  platform: isDesktopSite ? 'Linux armv7l' : 'WinCE',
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

/**
 * The screen of the head unit (SCREEN_W and SCREEN_H in src/host/host.h), or for a site that is to
 * think of a computer one of the same shape that is as wide as its page.
 */
const width = isDesktopSite ? 1024 : 768;
const height = Math.round((width * 4) / 3);

export const screen = {
  width,
  height,
  availWidth: width,
  availHeight: height,
  orientation: { type: 'portrait-primary', addEventListener() {} },
};
