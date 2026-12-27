// SPDX-License-Identifier: MIT
//
// Pages that keep the engine busy without an end.
import { clearAllTimers } from '../platform/timers.js';
import { askPerson } from './dialogs.js';
import { reloadPage } from './navigation.js';
import { page } from './state.js';

/**
 * Hook stopPageScripts. What the page has by now stays, and its links go on working.
 * @param {boolean} layoutIsHopeless  Its layout does not end either, so it is shown without design
 */
export const stopPageScripts = layoutIsHopeless => {
  page.scriptsAreStopped = true;
  page.isPlain = layoutIsHopeless;
  clearAllTimers();
  const whatIsLeft = layoutIsHopeless
    ? 'So it has been stopped, and you see its text without its design.'
    : 'So its scripts have been stopped. You can still read what is there.';
  askPerson(
    `This page is too much for the car: it kept working and did not come to an end. ${whatIsLeft}`,
    { no: 'Stay here', yes: 'Load again' },
    reloadPage,
  );
};
