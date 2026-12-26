// SPDX-License-Identifier: MIT
//
// alert, confirm and prompt.
//
// A page waits for the answer in the middle of its own work, and we cannot hold it there. So it
// hears "no" at first, which makes it stop as it should, and the question is shown. After a "yes"
// the tap that led to the question is done once more, and this time the page hears the answer at
// once. A question that did not come from a tap cannot be repeated: its answer stays "no", and
// the dialog says so.
import { moveFocus } from '../input/focus.js';
import { URL } from '../net/url.js';
import { markChanged } from './changes.js';
import {
  renderButton,
  renderButtonRow,
  renderModalCard,
  renderParagraph,
  renderTextField,
  SMALL_PRINT,
} from './overlay.js';
import { page } from './state.js';

const PRODUCT_NAME = 'Supernova';

/** What a page hears first */
const ANSWER_NO = { alert: undefined, confirm: false, prompt: null };

const BUTTON_LABELS = {
  confirm: { no: 'Cancel', yes: 'Yes' },
  prompt: { no: 'Cancel', yes: 'OK' },
};

/**
 * @typedef {object} Tap  What a person has done, and how to do it again
 * @property {Element} target
 * @property {() => void} repeat
 */

/** @typedef {{ kind: string, text: string, value: any }} Answer */

/**
 * @typedef {object} Dialog
 * @property {'alert' | 'confirm' | 'prompt'} kind
 * @property {string} text
 * @property {{ no: string, yes: string }} labels
 * @property {Tap | null} tap  What asked the question, if it was a tap
 * @property {Answer[]} earlierAnswers  To questions that the same tap asked before this one
 * @property {Element} no
 * @property {Element} yes
 * @property {Element | null} field  Only in a prompt
 */

/** @type {Dialog | null} */
let openDialog = null;

/** Messages of alert() that wait until the present one has been read @type {Dialog[]} */
const waitingAlerts = [];

/** @type {Tap | null} The tap whose consequences the page is working on */
let currentTap = null;

/**
 * While a tap is repeated: all the answers to its questions, and those that the page has not asked
 * for yet.
 * @type {{ all: Answer[], unused: Answer[] } | null}
 */
let knownAnswers = null;

/**
 * Runs what a tap leads to. If the page asks a question in the course of it, it can be repeated
 * with the answer.
 */
export const runTap = (target, action) => {
  const outerTap = currentTap;
  currentTap = { target, repeat: () => runTap(target, action) };
  try {
    return action();
  } finally {
    currentTap = outerTap;
  }
};

export const isDialogOpen = () => openDialog !== null;

/** Whether an element is one of ours: the field or a button of the open dialog. */
export const isDialogControl = element =>
  openDialog !== null &&
  (element === openDialog.no || element === openDialog.yes || element === openDialog.field);

export const isDialogField = element => isDialogControl(element) && element === openDialog.field;

const createDialog = (kind, text, { labels = BUTTON_LABELS[kind], tap, defaultText = '' }) => {
  const document = page.document;
  const field = kind === 'prompt' ? document.createElement('input') : null;
  field?.setAttribute('value', defaultText);
  return {
    kind,
    text,
    labels,
    tap,
    earlierAnswers: knownAnswers ? knownAnswers.all : [],
    no: document.createElement('button'),
    yes: document.createElement('button'),
    field,
  };
};

const show = dialog => {
  moveFocus(null);
  openDialog = dialog;
  markChanged();
};

/** A question of ours, not one of the page. onYes: what the second button does. */
export const askPerson = (text, labels, onYes) => {
  const tap = { target: page.document.documentElement, repeat: onYes };
  show(createDialog('confirm', text, { labels, tap }));
};

/** Returns the answer if this tap has been repeated for it; otherwise "no". */
const ask = (kind, message, defaultText) => {
  const text = String(message ?? '');
  const index = knownAnswers
    ? knownAnswers.unused.findIndex(answer => answer.kind === kind && answer.text === text)
    : -1;
  if (index >= 0) return knownAnswers.unused.splice(index, 1)[0].value;

  const dialog = createDialog(kind, text, { tap: currentTap, defaultText });
  if (!openDialog) show(dialog);
  else if (kind === 'alert') waitingAlerts.push(dialog);
  // Any other question while a dialog is open is lost: it has been answered with "no".
  return ANSWER_NO[kind];
};

export const alert = message => ask('alert', message);
export const confirm = message => ask('confirm', message);
export const prompt = (message, defaultText) => ask('prompt', message, defaultText ?? '');

const repeatTap = ({ kind, text, tap, earlierAnswers }, value) => {
  const all = [...earlierAnswers, { kind, text, value }];
  knownAnswers = { all, unused: [...all] };
  try {
    tap.repeat();
  } finally {
    knownAnswers = null;
  }
};

/** Closes the open dialog. isYes: with its second button, or with Enter in its field. */
export const answerDialog = isYes => {
  const dialog = openDialog;
  const value = dialog.kind === 'prompt' ? dialog.field.value : true;
  if (dialog.field && page.focused === dialog.field) moveFocus(null);
  openDialog = waitingAlerts.shift() || null;
  markChanged();

  const canRepeat = dialog.tap && dialog.tap.target.isConnected;
  if (isYes && dialog.kind !== 'alert' && canRepeat) repeatTap(dialog, value);
};

/** A tap on one of the buttons */
export const pressDialogButton = button => answerDialog(button === openDialog.yes);

/** The HTML of the open dialog, or an empty string */
export const renderDialog = () => {
  if (!openDialog) return '';
  const { kind, text, labels, tap, no, yes, field } = openDialog;
  const content = [
    renderParagraph(
      new URL(page.url).host || PRODUCT_NAME,
      'font-size:17px;color:#93a1bd;margin:0 0 10px',
    ),
    renderParagraph(text),
  ];
  if (kind === 'alert') {
    content.push(renderButtonRow([renderButton(no, 'OK', true)]));
  } else if (!tap) {
    content.push(
      renderParagraph(
        'The site asked this by itself, without a tap from you. To be safe, the answer was no.',
        SMALL_PRINT,
      ),
      renderButtonRow([renderButton(no, 'OK', true)]),
    );
  } else {
    if (field) content.push(renderTextField(field, page.focused === field));
    const buttons = [renderButton(no, labels.no, false), renderButton(yes, labels.yes, true)];
    content.push(renderButtonRow(buttons));
  }
  return renderModalCard(content.join(''));
};
