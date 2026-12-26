// SPDX-License-Identifier: MIT
//
// supernova://home: the logo with the search field, quick access, favorites.
import { element, withMarkup } from '../shared/dom.js';
import { icons } from '../shared/icons.js';
import { hostName, toUrl } from '../shared/address.js';
import { quickAccess } from '../shared/storage.js';
import { favoritesList, isEditingFavorites } from './favorites-list.js';

// Left and top, in percent of the card.
const STARS = [
  [6, 10],
  [31, 7],
  [71, 9],
  [89, 17],
  [18, 30],
  [79, 28],
  [83, 46],
  [25, 51],
  [10, 64],
];

const search = () => {
  const input = element('input', {
    name: 'q',
    type: 'url',
    autocomplete: 'off',
    placeholder: 'Search or enter an address',
  });
  const submit = event => {
    event.preventDefault();
    const url = toUrl(input.value);
    if (url) location.href = url;
  };
  return element(
    'form.search',
    { onsubmit: submit },
    withMarkup('div.glass', icons.search),
    input,
    Object.assign(withMarkup('button.primary', icons.arrow), { type: 'submit', ariaLabel: 'Open' }),
  );
};

const hero = () =>
  element(
    'section.hero',
    {},
    STARS.map(([left, top]) => element('div.star', { style: `left:${left}%;top:${top}%` })),
    element('img.logo', { src: 'shared/logo.svg', alt: '' }),
    element('img.wordmark', { src: 'shared/wordmark.svg', alt: 'Supernova Browser' }),
    search(),
  );

const tile = (site, render) => {
  const isBrand = /^(youtube|netflix)$/.test(site.icon);
  const picture = icons[site.icon]
    ? withMarkup(isBrand ? 'div.picture' : 'div.picture.wide', icons[site.icon])
    : element('div.picture', {}, element('div.letter', {}, (site.title || '?')[0].toUpperCase()));
  const remove = Object.assign(withMarkup('div.remove', icons.cross), {
    onclick: event => {
      event.stopPropagation();
      quickAccess.remove(site.url);
      render();
    },
  });
  return element(
    'div.tile',
    { onclick: () => (location.href = site.url) },
    picture,
    element('div.label', {}, site.title || hostName(site.url)),
    isEditingFavorites() && remove,
  );
};

const addTile = () => {
  const plus = withMarkup('div.round', icons.plus);
  return element(
    'div.tile',
    { onclick: () => (location.hash = 'add') },
    element('div.picture', {}, plus),
    element('div.label', {}, 'Add'),
  );
};

export const startView = render => [
  hero(),
  element('h2', {}, 'Quick access'),
  element(
    'div.tiles',
    {},
    quickAccess.all().map(site => tile(site, render)),
    addTile(),
  ),
  ...favoritesList(render),
];
