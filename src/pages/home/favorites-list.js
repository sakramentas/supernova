// SPDX-License-Identifier: MIT
//
// The list of favorites as the start view and the Favorites tab show it.
import { element } from '../shared/dom.js';
import { favorites } from '../shared/storage.js';
import { siteRow } from './site-row.js';

let isEditing = false;

export const isEditingFavorites = () => isEditing;

const actionsFor = (site, position) => {
  const remove = ['Remove', () => favorites.remove(site.url)];
  if (!isEditing) return [['Make it an app', () => supernova.saveSite({ url: site.url })], remove];
  return position > 0 ? [['Move up', () => favorites.moveUp(site.url)], remove] : [remove];
};

const row = (site, position, render) => {
  if (!isEditing) return siteRow(site, { actions: actionsFor(site, position), render });
  const buttons = actionsFor(site, position).map(([label, action]) =>
    element('button', { onclick: () => (action(), render()) }, label),
  );
  return element('div', {}, siteRow(site, { render }), element('div.menu', {}, buttons));
};

export const favoritesList = render => {
  const sites = favorites.all();
  if (!sites.length) isEditing = false;
  const edit = element(
    'button.text',
    {
      onclick: () => {
        isEditing = !isEditing;
        render();
      },
    },
    isEditing ? 'Done' : 'Edit',
  );
  const empty = element(
    'p.notice',
    {},
    'Open a site and tap the star at the top. It stays here, or becomes an app of its own.',
  );
  return [
    element('div.heading', {}, element('h2', {}, 'Favorites'), sites.length ? edit : null),
    ...(sites.length ? sites.map((site, position) => row(site, position, render)) : [empty]),
  ];
};
