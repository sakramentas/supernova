// SPDX-License-Identifier: MIT
//
// supernova://add: puts a site into quick access or makes an app of it.
import { element } from '../shared/dom.js';
import { hostName, toUrl } from '../shared/address.js';
import { quickAccess } from '../shared/storage.js';

const titleFrom = url => {
  const name = hostName(url).split('.')[0];
  return name ? name[0].toUpperCase() + name.slice(1) : url;
};

export const addView = () => {
  const address = element('input', { type: 'url', placeholder: 'example.com' });
  const title = element('input', { type: 'text', maxlength: 20, placeholder: 'Name (optional)' });
  const complaint = element('p.muted');
  const withAddress = action => () => {
    const url = toUrl(address.value);
    if (/^https:\/\/[^/]+\./.test(url) && !address.value.trim().includes(' ')) action(url);
    else complaint.textContent = 'This is not the address of a site. It looks like example.com';
  };
  return [
    element('h1', {}, 'Add a site'),
    element(
      'div.panel',
      {},
      element('label', {}, 'Address'),
      address,
      element('label', { style: 'margin-top:16px' }, 'Name'),
      title,
      complaint,
    ),
    element(
      'button.primary',
      {
        onclick: withAddress(url => {
          quickAccess.append({ url, title: title.value.trim() || titleFrom(url) });
          location.hash = 'home';
        }),
      },
      'Add to quick access',
    ),
    element(
      'button',
      { onclick: withAddress(url => supernova.saveSite({ url, title: title.value.trim() })) },
      'Make it an app on the car’s home screen',
    ),
    element(
      'p.muted.small',
      { style: 'margin-top:18px' },
      'An app of its own has its own name and icon beside the other apps and opens this site directly.',
    ),
  ];
};
