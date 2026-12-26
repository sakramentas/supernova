// SPDX-License-Identifier: MIT
//
// supernova://media: where videos and channels are.
import { element } from '../shared/dom.js';
import { card } from './site-row.js';

const link = (icon, title, subtitle, target) =>
  card({
    icon,
    title,
    subtitle,
    side: 'chevron',
    onclick: () => (location.href = target),
  });

export const mediaView = () => [
  element('h1', {}, 'Media'),
  link('video', 'Video library', 'Local and online content', '#videos'),
  link('television', 'Live TV', 'IPTV channel lists', '#tv'),
  element('h2', {}, 'Streaming services'),
  link('play', 'YouTube and Netflix', 'What works and what does not', 'https://www.youtube.com/'),
  element(
    'p.muted.small',
    { style: 'margin-top:20px' },
    'Pictures are shown only while the car is parked. The sound goes on while you drive.',
  ),
];
