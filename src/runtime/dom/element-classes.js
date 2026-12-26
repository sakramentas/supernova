// SPDX-License-Identifier: MIT
//
// linkedom has a class for each of these elements but makes plain HTMLElements of them. Pages do
// ask whether something is an HTMLDivElement, and forms get their members through their class.
import { registerHTMLClass } from 'linkedom/shared/register-html-class.js';
import { HTMLElement } from 'linkedom/html/element.js';
import { HTMLAreaElement } from 'linkedom/html/area-element.js';
import { HTMLAudioElement } from 'linkedom/html/audio-element.js';
import { HTMLBaseElement } from 'linkedom/html/base-element.js';
import { HTMLBodyElement } from 'linkedom/html/body-element.js';
import { HTMLBRElement } from 'linkedom/html/br-element.js';
import { HTMLDListElement } from 'linkedom/html/d-list-element.js';
import { HTMLDataElement } from 'linkedom/html/data-element.js';
import { HTMLDataListElement } from 'linkedom/html/data-list-element.js';
import { HTMLDetailsElement } from 'linkedom/html/details-element.js';
import { HTMLDirectoryElement } from 'linkedom/html/directory-element.js';
import { HTMLDivElement } from 'linkedom/html/div-element.js';
import { HTMLEmbedElement } from 'linkedom/html/embed-element.js';
import { HTMLFieldSetElement } from 'linkedom/html/field-set-element.js';
import { HTMLFontElement } from 'linkedom/html/font-element.js';
import { HTMLFormElement } from 'linkedom/html/form-element.js';
import { HTMLFrameElement } from 'linkedom/html/frame-element.js';
import { HTMLFrameSetElement } from 'linkedom/html/frame-set-element.js';
import { HTMLHeadElement } from 'linkedom/html/head-element.js';
import { HTMLHRElement } from 'linkedom/html/hr-element.js';
import { HTMLHtmlElement } from 'linkedom/html/html-element.js';
import { HTMLLabelElement } from 'linkedom/html/label-element.js';
import { HTMLLegendElement } from 'linkedom/html/legend-element.js';
import { HTMLLIElement } from 'linkedom/html/li-element.js';
import { HTMLMapElement } from 'linkedom/html/map-element.js';
import { HTMLMarqueeElement } from 'linkedom/html/marquee-element.js';
import { HTMLMenuElement } from 'linkedom/html/menu-element.js';
import { HTMLMeterElement } from 'linkedom/html/meter-element.js';
import { HTMLModElement } from 'linkedom/html/mod-element.js';
import { HTMLOListElement } from 'linkedom/html/o-list-element.js';
import { HTMLObjectElement } from 'linkedom/html/object-element.js';
import { HTMLOptGroupElement } from 'linkedom/html/opt-group-element.js';
import { HTMLOutputElement } from 'linkedom/html/output-element.js';
import { HTMLParagraphElement } from 'linkedom/html/paragraph-element.js';
import { HTMLParamElement } from 'linkedom/html/param-element.js';
import { HTMLPictureElement } from 'linkedom/html/picture-element.js';
import { HTMLPreElement } from 'linkedom/html/pre-element.js';
import { HTMLProgressElement } from 'linkedom/html/progress-element.js';
import { HTMLQuoteElement } from 'linkedom/html/quote-element.js';
import { HTMLSpanElement } from 'linkedom/html/span-element.js';
import { HTMLTableCaptionElement } from 'linkedom/html/table-caption-element.js';
import { HTMLTableCellElement } from 'linkedom/html/table-cell-element.js';
import { HTMLTableElement } from 'linkedom/html/table-element.js';
import { HTMLTableRowElement } from 'linkedom/html/table-row-element.js';
import { HTMLTrackElement } from 'linkedom/html/track-element.js';
import { HTMLUListElement } from 'linkedom/html/u-list-element.js';
import { HTMLVideoElement } from 'linkedom/html/video-element.js';

/** The one class that linkedom does not have. Its members are in disclosure.js. */
export class HTMLDialogElement extends HTMLElement {
  constructor(ownerDocument, localName = 'dialog') {
    super(ownerDocument, localName);
  }
}

const TAGS_OF_CLASSES = [
  [HTMLAreaElement, 'area'],
  [HTMLAudioElement, 'audio'],
  [HTMLBaseElement, 'base'],
  [HTMLBodyElement, 'body'],
  [HTMLBRElement, 'br'],
  [HTMLDListElement, 'dl'],
  [HTMLDataElement, 'data'],
  [HTMLDataListElement, 'datalist'],
  [HTMLDetailsElement, 'details'],
  [HTMLDirectoryElement, 'dir'],
  [HTMLDivElement, 'div'],
  [HTMLEmbedElement, 'embed'],
  [HTMLFieldSetElement, 'fieldset'],
  [HTMLFontElement, 'font'],
  [HTMLFormElement, 'form'],
  [HTMLFrameElement, 'frame'],
  [HTMLFrameSetElement, 'frameset'],
  [HTMLHeadElement, 'head'],
  [HTMLHRElement, 'hr'],
  [HTMLHtmlElement, 'html'],
  [HTMLLabelElement, 'label'],
  [HTMLLegendElement, 'legend'],
  [HTMLLIElement, 'li'],
  [HTMLMapElement, 'map'],
  [HTMLMarqueeElement, 'marquee'],
  [HTMLMenuElement, 'menu'],
  [HTMLMeterElement, 'meter'],
  [HTMLModElement, 'ins', 'del'],
  [HTMLOListElement, 'ol'],
  [HTMLObjectElement, 'object'],
  [HTMLOptGroupElement, 'optgroup'],
  [HTMLOutputElement, 'output'],
  [HTMLParagraphElement, 'p'],
  [HTMLParamElement, 'param'],
  [HTMLPictureElement, 'picture'],
  [HTMLPreElement, 'pre'],
  [HTMLProgressElement, 'progress'],
  [HTMLQuoteElement, 'blockquote', 'q'],
  [HTMLSpanElement, 'span'],
  [HTMLTableCaptionElement, 'caption'],
  [HTMLTableCellElement, 'td', 'th'],
  [HTMLTableElement, 'table'],
  [HTMLTableRowElement, 'tr'],
  [HTMLTrackElement, 'track'],
  [HTMLUListElement, 'ul'],
  [HTMLVideoElement, 'video'],
  [HTMLDialogElement, 'dialog'],
];

for (const [elementClass, ...tags] of TAGS_OF_CLASSES) registerHTMLClass(tags, elementClass);
