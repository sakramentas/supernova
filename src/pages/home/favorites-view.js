// SPDX-License-Identifier: MIT
//
// supernova://favorites: the sites that are apps in the car, and the favorites.
import { element } from '../shared/dom.js';
import { State, follow, isBusy } from '../shared/site-apps.js';
import { favoritesList } from './favorites-list.js';
import { siteRow } from './site-row.js';

let message = ''; // what the last order did

const remove = (app, render) => {
  if (!supernova.remove(app.id)) {
    message = 'The car is still busy with something else. Try again in a minute.';
    return;
  }
  message = `Removing ${app.name}…`;
  follow(
    () => {},
    ({ state, detail }) => {
      message =
        state === State.DONE
          ? `${app.name} is gone.`
          : `The car did not do that now. Try again in a minute. (error ${state}, detail ${detail})`;
      render();
    },
  );
};

// The page for saving a site also updates one: it looks for the site's icon and shows the progress.
const update = ({ id, name, url }) => supernova.saveSite({ url, title: name, app: id });

const actionsFor = (app, render) => {
  const actions = [['Remove', () => remove(app, render)]];
  if (app.old && app.url) actions.unshift(['Update', () => update(app)]);
  return actions;
};

export const favoritesView = render => {
  const status = supernova.state();
  const apps = status.apps.map(app => ({ ...app, name: app.name || 'Incomplete app' }));
  const rows = apps.map(app =>
    siteRow(
      { url: app.url || '', title: app.old ? `${app.name} (update available)` : app.name },
      { icon: 'app', actions: isBusy(status) ? [] : actionsFor(app, render), render },
    ),
  );
  return [
    rows.length > 0 && element('h2', { style: 'margin-top:4px' }, 'Apps on the car’s screen'),
    ...rows,
    message && element('p.notice', {}, message),
    ...favoritesList(render),
  ];
};
