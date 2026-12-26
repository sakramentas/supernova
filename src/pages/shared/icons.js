// SPDX-License-Identifier: MIT
//
// The icons of the built-in pages: 32 x 32, drawn with lines in the colour of the text.
const lines = (content, width = 2.4) =>
  `<svg viewBox="0 0 32 32" width="32" height="32" fill="none" stroke="currentColor" stroke-width="${width}" stroke-linecap="round" stroke-linejoin="round">${content}</svg>`;

export const icons = {
  page: lines('<rect x="5" y="5" width="22" height="22" rx="2"/><path d="M5 12H27"/>'),
  search: lines('<circle cx="14" cy="14" r="9"/><path d="M21 21L28 28"/>'),
  arrow: lines('<path d="M5 16H27M19 8L27 16L19 24"/>', 3),
  plus: lines('<path d="M16 5V27M5 16H27"/>'),
  screen: lines('<rect x="2" y="4" width="28" height="20" rx="4"/><path d="M10 29H22"/>'),
  television: lines(
    '<rect x="3" y="10" width="26" height="18" rx="3"/><path d="M10 3L16 10L22 3"/>',
  ),
  video: lines(
    '<rect x="4" y="4" width="24" height="24" rx="3"/><path d="M11 4V28M21 4V28M4 16H28M4 10H11M4 22H11M21 10H28M21 22H28"/>',
  ),
  play: lines('<rect x="3" y="5" width="26" height="22" rx="4"/><path d="M13 11L20 16L13 21Z"/>'),
  chevron: lines('<path d="M12 7L21 16L12 25"/>'),
  dots: '<svg viewBox="0 0 32 32" width="32" height="32" fill="currentColor"><circle cx="16" cy="7" r="2.2"/><circle cx="16" cy="16" r="2.2"/><circle cx="16" cy="25" r="2.2"/></svg>',
  cross: lines('<path d="M8 8L24 24M24 8L8 24"/>'),
  up: lines('<path d="M16 27V6M8 14L16 6L24 14"/>'),
  app: lines(
    '<rect x="4" y="4" width="10" height="10" rx="2.5"/><rect x="18" y="4" width="10" height="10" rx="2.5"/><rect x="4" y="18" width="10" height="10" rx="2.5"/><path d="M23 18V28M18 23H28"/>',
  ),
  globe: lines(
    '<circle cx="16" cy="16" r="12"/><path d="M4 16H28M16 4C9 11 9 21 16 28M16 4C23 11 23 21 16 28"/>',
  ),
  door: lines('<path d="M18 5H7V27H18M13 16H28M22 10L28 16L22 22"/>'),
  info: lines('<circle cx="16" cy="16" r="12"/><path d="M16 15V22M16 10V10.5"/>'),
  code: lines('<path d="M11 8L3 16L11 24M21 8L29 16L21 24"/>'),
  youtube:
    '<svg viewBox="0 0 58 40" width="58" height="40"><rect width="58" height="40" rx="9" fill="#E05252"/><path d="M23 10L42 20L23 30Z" fill="#fff"/></svg>',
  netflix:
    '<svg viewBox="0 0 36 42" width="36" height="42"><path d="M0 0H9L27 28V0H36V42H27L9 14V42H0Z" fill="#D93F4C"/></svg>',
};
