// SPDX-License-Identifier: MIT
//
// Makes elements without a framework:
//
//     element('div.card.wide', { onclick: open }, icon, 'Some text')
//
// Strings among the children become text, never markup: titles come from web sites.
export const element = (selector, properties = {}, ...children) => {
  const [tag, ...classes] = selector.split('.');
  const node = document.createElement(tag);
  if (classes.length) node.className = classes.join(' ');
  for (const [name, value] of Object.entries(properties)) {
    if (name.startsWith('on') || name === 'value') node[name] = value;
    else if (value !== false && value != null) node.setAttribute(name, value === true ? '' : value);
  }
  node.append(...children.flat().filter(child => child != null && child !== false));
  return node;
};

// For our own icons only.
export const withMarkup = (selector, markup) => {
  const node = element(selector);
  node.innerHTML = markup;
  return node;
};
