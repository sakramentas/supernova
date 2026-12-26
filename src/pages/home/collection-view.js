// SPDX-License-Identifier: MIT
//
// supernova://videos and supernova://tv: a field for an address and the list of what was opened.
import { element } from '../shared/dom.js';
import { toUrl } from '../shared/address.js';
import { channelLists, videos } from '../shared/storage.js';
import { siteRow } from './site-row.js';

const FREE_VIDEOS = [
  { title: 'Test video, works offline', url: 'app://local/demos/sample.mp4' },
  {
    title: 'Big Buck Bunny, a free film',
    url: 'https://raw.githubusercontent.com/mediaelement/mediaelement-files/master/big_buck_bunny.mp4',
  },
];

const fileName = url => decodeURIComponent(url.split(/[?#]/)[0].split('/').pop()) || url;

const collectionView =
  ({ title, placeholder, hint, icon, collection, others }) =>
  render => {
    const input = element('input', { type: 'url', placeholder });
    const open = event => {
      event.preventDefault();
      const url = toUrl(input.value);
      if (!/^https?:/.test(url)) return;
      collection.add({ url, title: fileName(url) });
      location.href = url;
    };
    const saved = collection.all().map(site =>
      siteRow(site, {
        icon,
        render,
        actions: [['Remove from this list', () => collection.remove(site.url)]],
      }),
    );
    return [
      element('h1', {}, title),
      element(
        'form.panel',
        { onsubmit: open },
        input,
        element('button.primary', { type: 'submit' }, 'Open address'),
        element('p.muted.small', { style: 'margin:14px 0 0' }, hint),
      ),
      saved.length > 0 && element('h2', {}, 'Opened before'),
      ...saved,
      ...(others.length ? [element('h2', {}, 'To try it out')] : []),
      ...others.map(site => siteRow(site, { icon, render })),
    ];
  };

export const videosView = collectionView({
  title: 'Video library',
  placeholder: 'Address of a video',
  hint: 'mp4, webm, mp3 and HLS streams (m3u8), over https.',
  icon: 'video',
  collection: videos,
  others: FREE_VIDEOS,
});

export const channelsView = collectionView({
  title: 'Live TV',
  placeholder: 'Address of a channel list',
  hint: 'The m3u list of your provider. The car lets only https on the standard port 443 out, so channels at other addresses do not open.',
  icon: 'television',
  collection: channelLists,
  others: [],
});
