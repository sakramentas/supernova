// SPDX-License-Identifier: MIT
//
// A page begins: its document is made, the global object becomes its window, and its scripts run.
import { parseHTML } from 'linkedom';
import { installCanvas } from '../dom/canvas.js';
import { installDisclosure } from '../dom/disclosure.js';
import { installDocumentMembers } from '../dom/document-members.js';
import { completeStructure } from '../dom/document-structure.js';
import { fire, fireAtWindow, runBodyLoadHandler } from '../dom/events.js';
import { installFormFields } from '../dom/form-fields.js';
import { installForms } from '../dom/forms.js';
import { installGeometry } from '../dom/geometry.js';
import { installHandlerProperties } from '../dom/handler-properties.js';
import { installInteraction } from '../dom/interaction.js';
import { installInterfaces } from '../dom/interfaces.js';
import { installLinkList } from '../dom/link-list.js';
import { absoluteUrl, isBuiltInUrl } from '../net/addresses.js';
import { logError } from '../platform/console.js';
import { supernovaApi } from '../site-app/supernova-api.js';
import { installFullscreen } from '../video/fullscreen.js';
import { installMedia, openFirstMedia } from '../video/media-element.js';
import { watchForBlankPage } from './blank-page-notice.js';
import { offerOtherSearchAtCaptcha } from './captcha-notice.js';
import { markChanged } from './changes.js';
import { beginHistory } from './history.js';
import { installImages } from './images.js';
import { loadLink } from './links.js';
import { readImportMap } from './modules.js';
import { requestDocumentScripts } from './scripts.js';
import { page } from './state.js';
import { holdRenderingUntil } from './style-sheets.js';
import { installElementNames, installWindow } from './window.js';

const EMPTY_PAGE = '<!DOCTYPE html><html><head></head><body></body></html>';

const createDocument = html => {
  const { document } = parseHTML(html || EMPTY_PAGE);
  completeStructure(document);
  return document;
};

const installMembers = standsForMedia => {
  installInterfaces(page.document); // first: the others add to these classes
  installWindow();
  installGeometry();
  installImages();
  installCanvas();
  installInteraction();
  installHandlerProperties();
  installMedia(standsForMedia);
  installFullscreen();
  installFormFields();
  installForms();
  installLinkList();
  installDisclosure();
  installDocumentMembers();
};

const setReadyState = state => {
  page.readyState = state;
  fire(page.document, 'readystatechange', {}, false);
};

/** Style sheets come first, then the scripts in their order, then the events that end the start. */
const runDocument = async standsForMedia => {
  const { document } = page;
  const sheets = [...document.querySelectorAll('link')].map(loadLink);
  const runScripts = requestDocumentScripts(document);
  await holdRenderingUntil(Promise.all(sheets));
  markChanged();
  await runScripts();

  setReadyState('interactive');
  fire(document, 'DOMContentLoaded');
  setReadyState('complete');
  fireAtWindow('load');
  runBodyLoadHandler(document.body);

  openFirstMedia(standsForMedia);
  markChanged();
  offerOtherSearchAtCaptcha();
  watchForBlankPage();
};

/** Hook startPage. isStandIn: our own page, shown at the address of a video or of another site */
export const startPage = (url, html, isStandIn) => {
  page.url = url;
  page.isBuiltIn = isStandIn || isBuiltInUrl(url);
  beginHistory(url);
  page.document = createDocument(html);
  const base = page.document.querySelector('base[href]');
  if (base) page.baseHref = absoluteUrl(base.getAttribute('href'));

  installMembers(isStandIn);
  if (isBuiltInUrl(url)) globalThis.supernova = supernovaApi;
  installElementNames();
  readImportMap(page.document);
  runDocument(isStandIn).catch(logError);
};
