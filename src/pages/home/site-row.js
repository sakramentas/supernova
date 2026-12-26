// SPDX-License-Identifier: MIT
//
// One line of a list of sites: icon, title, address, and a menu behind the three dots.
import { element, withMarkup } from '../shared/dom.js';
import { icons } from '../shared/icons.js';
import { hostName, toShownAddress } from '../shared/address.js';

export const card = ({ icon, title, subtitle, side, onclick, onside }) =>
  element(
    'div.card',
    { onclick },
    withMarkup('div.icon', icons[icon]),
    element('div.body', {}, element('div.title', {}, title), element('div.subtitle', {}, subtitle)),
    side &&
      Object.assign(withMarkup('div.side', icons[side]), {
        onclick: event => {
          if (!onside) return;
          event.stopPropagation();
          onside();
        },
      }),
  );

let openMenu = ''; // the address of the site whose menu is open

export const closeMenu = () => {
  openMenu = '';
};

// `actions` are [label, function] pairs. Without any, the row has no dots.
export const siteRow = (site, { icon = 'page', actions = [], render }) => {
  const title = site.title || hostName(site.url) || site.url;
  const row = card({
    icon,
    title,
    subtitle: toShownAddress(site.url),
    side: actions.length ? 'dots' : null,
    onclick: () => (location.href = site.url),
    onside: () => {
      openMenu = openMenu === site.url ? '' : site.url;
      render();
    },
  });
  if (openMenu !== site.url || !actions.length) return row;
  const menu = element(
    'div.menu',
    {},
    actions.map(([label, action]) =>
      element('button', { onclick: () => (closeMenu(), action(), render()) }, label),
    ),
  );
  return element('div', {}, row, menu);
};
