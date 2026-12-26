// SPDX-License-Identifier: MIT
//
// The sheet of a <style>, as scripts see it: they can read its rules, insert and delete some.
// Libraries that keep the styles in scripts write them only this way. A rule stays a text here;
// reading CSS is the engine's work.
//
// build.mjs puts this module in the place of cssomnom, the CSS parser of linkedom, which is large.
import { markChanged } from '../page/changes.js';

const STYLE_RULE = 1; // CSSRule.type
const MEDIA_RULE = 4;

/** Where the string that begins at `start` ends. */
const endOfString = (text, start) => {
  const quote = text[start];
  let index = start + 1;
  while (index < text.length && text[index] !== quote) index += text[index] === '\\' ? 2 : 1;
  return index;
};

/** Cuts a sheet into its outermost rules. */
const splitRules = text => {
  const rules = [];
  let depth = 0;
  let ruleStart = 0;
  for (let index = 0; index < text.length; index++) {
    const character = text[index];
    if (character === '"' || character === "'") {
      index = endOfString(text, index);
    } else if (character === '/' && text[index + 1] === '*') {
      const commentEnd = text.indexOf('*/', index + 2);
      if (commentEnd < 0) break;
      index = commentEnd + 1;
    } else if (character === '{') {
      depth++;
    } else if (character === '}' || character === ';') {
      if (character === '}') depth--;
      if (depth === 0) {
        rules.push(text.slice(ruleStart, index + 1).trim());
        ruleStart = index + 1;
      }
    }
  }
  return rules;
};

class Rule {
  constructor(text, sheet) {
    this.cssText = text;
    this.parentStyleSheet = sheet;
    this.type = text[0] === '@' ? MEDIA_RULE : STYLE_RULE;
  }

  get selectorText() {
    return this.cssText.split('{')[0].trim();
  }
}

class StyleSheet {
  constructor(text) {
    /** A script has changed the rules: the text of the <style> element does not hold any more. */
    this._isChanged = false;
    this.type = 'text/css';
    this.disabled = false;
    this._setRules(text);
  }

  get rules() {
    return this.cssRules;
  }

  insertRule(text, index = 0) {
    this.cssRules.splice(index, 0, new Rule(String(text), this));
    this._noteChange();
    return index;
  }

  deleteRule(index) {
    this.cssRules.splice(index, 1);
    this._noteChange();
  }

  addRule(selector, declarations, index = this.cssRules.length) {
    this.insertRule(`${selector}{${declarations}}`, index);
    return -1;
  }

  removeRule(index = 0) {
    this.deleteRule(index);
  }

  replaceSync(text) {
    this._setRules(text);
    this._noteChange();
  }

  async replace(text) {
    this.replaceSync(text);
    return this;
  }

  _setRules(text) {
    this.cssRules = splitRules(text).map(rule => new Rule(rule, this));
  }

  _noteChange() {
    this._isChanged = true;
    markChanged();
  }

  _toText() {
    return this.cssRules.map(rule => rule.cssText).join('\n');
  }
}

/** The one function of cssomnom that linkedom calls. */
export const parse = text => new StyleSheet(text);
