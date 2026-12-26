// SPDX-License-Identifier: MIT
//
// The home page. It shows one of several views, named by the part of the address behind the #:
// supernova://media is home.html#media. The navigation bar below is not part of the page; the
// engine draws it (src/engine/ui/navigation_bar.h).
import { startView } from './start-view.js';
import { addView } from './add-view.js';
import { favoritesView } from './favorites-view.js';
import { mediaView } from './media-view.js';
import { channelsView, videosView } from './collection-view.js';
import { settingsView } from './settings-view.js';

const views = {
  home: startView,
  add: addView,
  favorites: favoritesView,
  media: mediaView,
  videos: videosView,
  tv: channelsView,
  settings: settingsView,
};

const show = () => {
  const view = views[location.hash.slice(1)] || startView;
  const container = document.getElementById('view');
  // A view calls render() again after it has changed something.
  const render = () => container.replaceChildren(...[view(render)].flat().filter(Boolean));
  render();
};

addEventListener('hashchange', () => {
  show();
  scrollTo(0, 0);
});
show();
