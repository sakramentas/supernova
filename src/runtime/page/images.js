// SPDX-License-Identifier: MIT
import { native } from '../native.js';
import { absoluteUrl } from '../net/addresses.js';
import { requestResource } from '../net/requests.js';

/** Hook imageWanted. The engine decodes the picture and shows it. */
export const loadImage = async url => {
  const bytes = await requestResource(absoluteUrl(url)).catch(() => null);
  native.setImage(url, bytes);
};
