// SPDX-License-Identifier: MIT
//
// supernova://settings
import { element } from '../shared/dom.js';
import { card } from './site-row.js';

// The language that sites are asked for. The browser itself speaks English.
const LANGUAGES = [
  ['en-US', 'English'],
  ['pt-BR', 'Português (Brasil)'],
  ['pt-PT', 'Português (Portugal)'],
  ['de-DE', 'Deutsch'],
  ['es-ES', 'Español'],
  ['fr-FR', 'Français'],
  ['it-IT', 'Italiano'],
  ['nl-NL', 'Nederlands'],
  ['sv-SE', 'Svenska'],
  ['nb-NO', 'Norsk'],
  ['da-DK', 'Dansk'],
  ['pl-PL', 'Polski'],
];

const DEMOS = [
  ['hello', 'Hello, a clock and a counter'],
  ['form', 'Fields and buttons'],
  ['vue', 'A small Vue app'],
  ['preact', 'A small Preact app'],
  ['video', 'A video inside a page'],
];

let signedOut = false;

const languagePanel = () => {
  const current = supernova.language();
  const options = LANGUAGES.map(([code, name]) =>
    element('option', { value: code, selected: code === current }, name),
  );
  const select = element(
    'select',
    { onchange: event => supernova.setLanguage(event.target.value) },
    options,
  );
  return element(
    'div.panel',
    {},
    element('label', {}, 'Language of web sites'),
    select,
    element(
      'p.muted.small',
      { style: 'margin:14px 0 0' },
      'Sites that speak several languages choose this one. It counts for pages that you open from now on.',
    ),
  );
};

export const settingsView = render => [
  element('h1', {}, 'Settings'),
  languagePanel(),
  element('h2', {}, 'Privacy'),
  card({
    icon: 'door',
    title: signedOut ? 'Signed out everywhere' : 'Sign out of all sites',
    subtitle: signedOut ? 'All cookies are deleted' : 'Deletes all cookies',
    onclick: () => {
      supernova.clearCookies();
      signedOut = true;
      render();
    },
  }),
  element('h2', {}, 'About'),
  card({
    icon: 'info',
    title: `Supernova ${supernova.version}`,
    subtitle: 'Free software from github.com/sakramentas/supernova',
  }),
  element('h2', {}, 'For developers'),
  ...DEMOS.map(([name, title]) =>
    card({
      icon: 'code',
      title,
      subtitle: `supernova://demos/${name}`,
      side: 'chevron',
      onclick: () => (location.href = `app://local/demos/${name}.html`),
    }),
  ),
];
