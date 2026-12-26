// SPDX-License-Identifier: MIT
//
// supernova://save-site: makes an app of its own out of a site, or puts it into the favorites.
// What is known of the site is in the address after the question mark, as JSON:
//
//     { url, title, names: [], colour, icons: [{ src, sizes, apple }], manifest, app }
//
// Only the url is certain to be there. With `app`, the id of an installed app of this site, the page
// updates that one.
import { hostName, toShownAddress } from '../shared/address.js';
import { favorites } from '../shared/storage.js';
import { State, follow } from '../shared/site-apps.js';
import { clean, nameFromHost, suggestName } from './site-name.js';
import { askManifest, askSite } from './site-info.js';
import { loadIcons, usableColour } from './site-icon.js';
import { failures, unknownFailure } from './messages.js';

const HOME = 'app://local/home.html';
const LETTER_COLOURS = [0xff7738ed, 0xffdf459d, 0xffe0693f, 0xff2fa36b, 0xff3b7dd8, 0xff3b4a68];
const MAX_WAIT_FOR_ICON_MS = 8000;

const $ = id => document.getElementById(id);
const site = JSON.parse(decodeURIComponent(location.search.slice(1)));
const isUpdate = Boolean(site.app);
const title = isUpdate ? 'Update this app' : 'Save this site';

// The icons to choose from: pictures of the site first, then a letter on a colour.
const letterIcon = { picture: null, colour: LETTER_COLOURS[0] };
const choices = [letterIcon];
let chosen = 0;
let iconIsPicked = false; // by a person
let nameIsTyped = isUpdate;
let searchIsOver = false; // for icons

const siteName = () => clean($('name').value) || nameFromHost(site.url);

/* ---- name and icon ---- */

let previews = 0;
const showIcon = () => {
  const { picture, colour } = choices[chosen];
  const src = `site-app-icon:${++previews}`;
  supernova.previewIcon(src, picture, siteName()[0].toUpperCase(), colour);
  $('icon').innerHTML = `<img src="${src}">`;
};

const nextIcon = () => {
  iconIsPicked = true;
  if (choices[chosen] !== letterIcon) {
    chosen++;
  } else {
    // the letter goes through its colours, then the pictures come again
    const next = LETTER_COLOURS.indexOf(letterIcon.colour) + 1;
    letterIcon.colour = LETTER_COLOURS[next % LETTER_COLOURS.length];
    if (next === LETTER_COLOURS.length) chosen = 0;
  }
  showIcon();
};

const addPicture = picture => {
  const position = choices.length - 1; // before the letter, after better pictures
  choices.splice(position, 0, { picture, colour: letterIcon.colour });
  if (!iconIsPicked) chosen = 0;
  else if (chosen >= position) chosen++;
  searchIsOver = true; // the best one comes first: no need to wait for the others
  showIcon();
};

const showSuggestedName = names => {
  if (!nameIsTyped) $('name').value = suggestName({ url: site.url, title: site.title, names });
};

const learnAboutSite = async () => {
  let { names = [], colour = '', icons = [], manifest = '' } = site;
  if (!site.icons) {
    try {
      const answer = await askSite(site.url);
      ({ names, colour, icons, manifest } = answer);
      site.title ||= answer.title;
    } catch (error) {
      console.log(`[save-site] the site did not answer: ${error}`);
    }
  }
  showSuggestedName(names);
  if (manifest) {
    try {
      const answer = await askManifest(manifest);
      showSuggestedName([...answer.names, ...names]);
      icons = [...icons, ...answer.icons];
      colour ||= answer.colour;
    } catch (error) {
      console.log(`[save-site] manifest: ${error}`);
    }
  }
  letterIcon.colour = usableColour(colour) || letterIcon.colour;
  showIcon();
  await loadIcons(icons, site.url, addPicture);
  searchIsOver = true;
};

/* ---- the three states of the page ---- */

const showSection = id => {
  for (const section of ['choices', 'progress', 'result']) $(section).hidden = section !== id;
  $('name').disabled = id === 'progress';
};

const showProgress = (percent, text) => {
  showSection('progress');
  $('bar').style.width = `${Math.max(4, Math.round(percent))}%`;
  $('step').textContent = text;
};

const showResult = ({ heading, explanation, details = '', next, onNext }) => {
  showSection('result');
  $('heading').textContent = heading;
  $('explanation').textContent = explanation;
  $('details').textContent = details;
  $('next').textContent = next;
  $('next').onclick = onNext;
};

const askAgain = () => {
  $('heading').textContent = title;
  showSection('choices');
};

const openSite = () => {
  location.href = site.url;
};

const goHome = () => {
  location.href = HOME;
};

/* ---- installing ---- */

const onInstallProgress = ({ state, percent }) => {
  if (state === State.PACKING) showProgress(percent * 0.6, 'Building the app…');
  else if (percent < 60) showProgress(65, 'Asking the head unit to install it…');
  else showProgress(85, 'The head unit is installing it…');
};

const onInstallEnd = ({ state, detail, id }) => {
  if (state === State.DONE && isUpdate) {
    showResult({
      heading: `${siteName()} is up to date`,
      explanation:
        'Open it from the list of apps in the car. What it had stored, such as your sign-in, is still there.',
      next: 'Back to the start',
      onNext: goHome,
    });
    $('go-home').hidden = true;
  } else if (state === State.DONE) {
    showResult({
      heading: `${siteName()} is on the home screen`,
      explanation:
        'Open the list of apps in the car: it is there, with this icon. If it does not show up at once, leave the list and come back. The arrow at its top right hides the bar with the buttons, so that the site has the whole screen.',
      next: 'Open the site here',
      onNext: openSite,
    });
  } else if (state === State.AFTER_RESTART) {
    showResult({
      heading: `${siteName()} is ready`,
      explanation:
        'The head unit did not want to install the app now, so everything has been put in its place. It shows up in the list of apps after the head unit has restarted: switch the car off, lock it, and come back later.',
      details: `way 2 | detail ${detail} | app ${id}`,
      next: 'Open the site here',
      onNext: openSite,
    });
  } else {
    const [heading, explanation] = failures[state] || unknownFailure;
    showResult({
      heading,
      explanation,
      details: `error ${state} | detail ${detail} | app ${id}`,
      next: 'Try again',
      onNext: askAgain,
    });
  }
};

const orderInstallation = () => {
  const { picture, colour } = choices[chosen];
  const letter = siteName()[0].toUpperCase();
  if (!isUpdate) return supernova.install(siteName(), site.url, picture, letter, colour);
  // An app whose site shows no icon now keeps the one that it has.
  const keepsIcon = !picture && !iconIsPicked;
  return supernova.update(site.app, siteName(), picture, keepsIcon ? '' : letter, colour);
};

const install = () => {
  if (orderInstallation()) {
    follow(onInstallProgress, onInstallEnd);
  } else {
    onInstallEnd({ state: State.BUSY, detail: 0, id: 0 });
  }
};

// A finger may be faster than the site: gives the icon a little time.
const installWhenIconIsKnown = () => {
  const deadline = Date.now() + MAX_WAIT_FOR_ICON_MS;
  $('heading').textContent = `${isUpdate ? 'Updating' : 'Making'} the app ${siteName()}`;
  showProgress(4, 'Looking for the icon…');
  const wait = () => {
    if (searchIsOver || iconIsPicked || Date.now() > deadline) install();
    else setTimeout(wait, 200);
  };
  wait();
};

/* ---- favorites ---- */

const showFavoriteButton = () => {
  $('favorite').textContent = favorites.has(site.url)
    ? 'Remove from favorites'
    : 'Only add to favorites';
};

const toggleFavorite = () => {
  if (favorites.has(site.url)) {
    favorites.remove(site.url);
    showFavoriteButton();
  } else {
    favorites.add({ url: site.url, title: siteName() });
    goHome();
  }
};

/* ---- start ---- */

const sumOfLetters = [...hostName(site.url)].reduce((sum, c) => sum + c.charCodeAt(0), 0);
letterIcon.colour = LETTER_COLOURS[sumOfLetters % LETTER_COLOURS.length];

$('address').textContent = toShownAddress(site.url);
$('change-icon').onclick = nextIcon;
$('install').onclick = installWhenIconIsKnown;
$('favorite').onclick = toggleFavorite;
$('go-home').onclick = goHome;
$('name').addEventListener('input', () => {
  nameIsTyped = true;
  if (choices[chosen] === letterIcon) showIcon();
});

const installed = supernova.state().apps.find(app => app.url === site.url);
if (isUpdate) {
  $('heading').textContent = title;
  $('name').value = site.title;
  $('install').textContent = 'Update';
  $('favorite').hidden = true;
  $('note').textContent =
    'The app gets the newest Supernova, this name and this icon. If the site has no icon to show, the app keeps its own. You stay signed in.';
} else if (installed) {
  $('heading').textContent = `${installed.name} is on the home screen already`;
  $('install').textContent = 'Add it once more';
  $('install').className = '';
}
showFavoriteButton();
showSuggestedName(site.names || []);
showIcon();
learnAboutSite();
