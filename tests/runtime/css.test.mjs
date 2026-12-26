// SPDX-License-Identifier: MIT
//
// Modern CSS as the layout library gets it (src/engine/css_compat.h), checked through the desktop
// program.
import assert from 'node:assert/strict';
import { describe, test } from 'node:test';
import { translateCss } from './helpers/browser.mjs';

const translates = (name, css, expected) =>
  test(name, async () => assert.equal(await translateCss(css), expected));

describe('colours', () => {
  translates(
    'oklch() becomes rgb()',
    '@layer a{.x{color:oklch(63.7% .237 25.331)}}',
    '@layer a{.x{color:rgb(251,44,54);}}',
  );
  translates(
    'color-mix() with transparent becomes rgba()',
    '.d{background:color-mix(in oklab, #fff 50%, transparent)}',
    '.d{background:rgba(255,255,255,0.5);}',
  );
  translates(
    'color-mix() keeps !important',
    '.d{background:color-mix(in srgb, red, blue 25%) !important}',
    '.d{background:rgb(191,0,64) !important;}',
  );
  translates(
    'color-mix() finds the colour that a variable stands for',
    ':root{--c:oklch(100% 0 0)}.d{color:color-mix(in oklab,var(--c) 40%,transparent)}',
    ':root{--c:rgb(255,255,255);}.d{color:rgba(255,255,255,0.4);}',
  );
  // The colour of the text is not known while the sheet is read.
  translates(
    'color-mix() with currentcolor takes a grey for it',
    '.d{color:color-mix(in oklab,currentcolor 50%,transparent)}',
    '.d{color:rgb(128,128,128);}',
  );
  translates(
    'color-mix() with currentcolor in a border is transparent grey',
    '.d{border-color:color-mix(in oklab,currentcolor 20%,transparent)}',
    '.d{border-color:rgba(128,128,128,0.2);}',
  );
});

describe('nested rules', () => {
  translates(
    '"&" and a descendant become rules of their own',
    '.a{color:red;&:hover{color:blue}.b{top:3px}}',
    '.a{color:red;}.a:hover{color:blue;}.a .b{top:3px;}',
  );
  translates(
    'a list of parents is put into :is()',
    '.a,.c{.b{top:3px}}',
    ':is(.a,.c) .b{top:3px;}',
  );
  translates(
    '@media in a rule goes around it',
    '.m\\:x{@media (width>=48rem){top:0}}',
    '@media (width>=48rem){.m\\:x{top:0;}}',
  );
});

describe('properties and units', () => {
  translates(
    ':host is left out and padding-inline becomes left and right',
    ':root,:host{--s:.25rem}.p{padding-inline:calc(var(--s)*4)}',
    ':root{--s:.25rem;}.p{padding-left:calc(var(--s)*4);padding-right:calc(var(--s)*4);}',
  );
  translates(
    'margin-inline becomes left and right, beside a url() with odd characters',
    '.e{margin-inline:auto;background:url(a;b}.png)}',
    '.e{margin-left:auto;margin-right:auto;background:url(a;b}.png);}',
  );
  translates(
    'margin-block with two values and !important',
    '.e{margin-block:1px 2px!important}',
    '.e{margin-top:1px!important;margin-bottom:2px!important;}',
  );
  translates(
    'place-items and place-content become two properties each',
    '.s{place-items:center}.t{place-content:start end!important}',
    '.s{align-items:center;justify-items:center;}.t{align-content:start!important;justify-content:end!important;}',
  );
  translates(
    'env() becomes its second value or 0px',
    '.s{padding:calc(8px + env(safe-area-inset-top)) 16px max(7px,env(safe-area-inset-bottom, 3px))}',
    '.s{padding:calc(8px + 0px) 16px max(7px,3px);}',
  );
  translates(
    'dvh, svh and lvw become vh and vw, but not in a class name',
    '.h{height:100dvh;min-height:calc(50svh - 2lvw)}.h-dvh{top:1px}',
    '.h{height:100vh;min-height:calc(50vh - 2vw);}.h-dvh{top:1px;}',
  );
  translates(
    'the largest number of the standard becomes 9999px',
    '.r{border-radius:3.40282e38px}',
    '.r{border-radius:9999px;}',
  );
  translates(
    'infinity becomes 9999',
    '.r{border-radius:calc(infinity*1px)}',
    '.r{border-radius:calc(9999*1px);}',
  );
  translates(
    'calc() without anything new stays',
    '.f{width:calc(100% - 2rem)}',
    '.f{width:calc(100% - 2rem);}',
  );
});

describe('rules with "@"', () => {
  translates(
    '@property gives its variable the first value',
    '@property --z{syntax:"*";inherits:false;initial-value:0}.a{top:0}',
    '@layer first-values{*,::before,::after{--z:0;}}.a{top:0;}',
  );
  translates(
    '@supports is answered for color-mix() and stays for display',
    '@supports (color:color-mix(in lab,red,red)){.a{top:0}}@supports (display:grid){.a{top:1px}}',
    '.a{top:0;}@supports (display:grid){.a{top:1px;}}',
  );
  translates(
    '@container becomes @media',
    '@container card (width>10px){.a{top:0}}',
    '@media (width>10px){.a{top:0;}}',
  );
  translates(
    '@keyframes and @import stay, an empty rule goes',
    '@keyframes k{from{top:0}to{top:1px}}@import "x";.a{}',
    '@keyframes k{from{top:0}to{top:1px}}@import "x";',
  );
});

describe('broken sheets', () => {
  translates(
    'comments go and a brace in a string is no brace',
    "/* it's { */.g{content:'}'}",
    ".g{content:'}';}",
  );
  translates('a missing brace at the end is added', '.a{top:0', '.a{top:0;}');
  translates('a brace too many at the beginning is left out', '}.a{top:0}', '.a{top:0;}');
  translates('an open url( ends with the sheet', '.a{background:url(', '.a{background:url(;}');
  translates('an empty sheet stays empty', '', '');
});
