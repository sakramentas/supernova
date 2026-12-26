// SPDX-License-Identifier: MIT
//
// Makes the classes of the DOM global, so that pages can extend them and ask with instanceof.

/** Classes that linkedom has. Some of them belong to one document, so they are taken from it. */
const LINKEDOM_CLASSES = [
  'Node',
  'Element',
  'Event',
  'CustomEvent',
  'InputEvent',
  'EventTarget',
  'NodeList',
  'Text',
  'Comment',
  'DocumentFragment',
  'DocumentType',
  'Document',
  'ShadowRoot',
  'SVGElement',
  'Attr',
  'CharacterData',
  'customElements',
  'MutationObserver',
  'DOMParser',
  'Image',
  'Range',
  'CSSStyleDeclaration',
  'HTMLElement',
  'HTMLInputElement',
  'HTMLTextAreaElement',
  'HTMLSelectElement',
  'HTMLOptionElement',
  'HTMLButtonElement',
  'HTMLFormElement',
  'HTMLAnchorElement',
  'HTMLImageElement',
  'HTMLDivElement',
  'HTMLSpanElement',
  'HTMLIFrameElement',
  'HTMLCanvasElement',
  'HTMLVideoElement',
  'HTMLAudioElement',
  'HTMLMediaElement',
  'HTMLSourceElement',
  'HTMLScriptElement',
  'HTMLStyleElement',
  'HTMLLinkElement',
  'HTMLTemplateElement',
  'HTMLBodyElement',
  'HTMLUListElement',
  'HTMLLIElement',
  'HTMLTableElement',
  'HTMLDetailsElement',
  'HTMLLabelElement',
  'HTMLHeadingElement',
  'HTMLParagraphElement',
  'HTMLPreElement',
  'HTMLOListElement',
  'HTMLTableRowElement',
  'HTMLTableCellElement',
  'HTMLTableSectionElement',
  'HTMLFieldSetElement',
  'HTMLLegendElement',
  'HTMLOptGroupElement',
  'HTMLOutputElement',
  'HTMLProgressElement',
  'HTMLMeterElement',
  'HTMLPictureElement',
  'HTMLMetaElement',
  'HTMLHeadElement',
  'HTMLHtmlElement',
  'HTMLTitleElement',
  'HTMLHRElement',
  'HTMLBRElement',
  'HTMLSlotElement',
  'HTMLObjectElement',
  'HTMLEmbedElement',
  'HTMLUnknownElement',
];

/** Classes that linkedom does not have. All they add to Event is what the page puts in. */
const EVENT_CLASSES = [
  'UIEvent',
  'MouseEvent',
  'PointerEvent',
  'TouchEvent',
  'KeyboardEvent',
  'FocusEvent',
  'SubmitEvent',
  'PopStateEvent',
  'HashChangeEvent',
  'MessageEvent',
  'ErrorEvent',
  'ProgressEvent',
  'AnimationEvent',
  'TransitionEvent',
  'WheelEvent',
];

/** linkedom's own lacks some of these. */
const NodeFilter = {
  FILTER_ACCEPT: 1,
  FILTER_REJECT: 2,
  FILTER_SKIP: 3,
  SHOW_ALL: 0xffffffff,
  SHOW_ELEMENT: 1,
  SHOW_TEXT: 4,
  SHOW_COMMENT: 128,
  SHOW_DOCUMENT: 256,
  SHOW_DOCUMENT_FRAGMENT: 1024,
};

const createEventClass = () =>
  class extends globalThis.Event {
    constructor(type, properties = {}) {
      super(type, properties);
      for (const name in properties) if (!(name in this)) this[name] = properties[name];
    }
  };

export const installInterfaces = document => {
  const view = document.defaultView;
  for (const name of LINKEDOM_CLASSES) {
    if (view[name] !== undefined) globalThis[name] = view[name];
  }
  for (const name of EVENT_CLASSES) globalThis[name] ||= createEventClass();
  globalThis.NodeFilter = NodeFilter;
};
