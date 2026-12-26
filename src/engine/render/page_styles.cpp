// SPDX-License-Identifier: MIT
#include "engine/render/page_styles.h"

#include <string>

using namespace litehtml;

// These rules follow litehtml's own ones.
static const char BROWSER_RULES[] = R"(
/* Controls are larger than on a desk, since they are for fingers. */
input, select, textarea, button { font-size: 18px }
body { font-family: Inter }

video { object-fit: contain }
audio { width: 480px; max-width: 100%; height: 72px }
audio:not([controls]) { display: none }

summary { display: list-item; list-style: disclosure-closed inside }
details[open]>summary:first-of-type { list-style-type: disclosure-open }
details:not([open])>:not(summary:first-of-type) { display: none }

dialog {
  display: block; position: absolute; left: 0; right: 0; width: fit-content; height: fit-content;
  margin: auto; padding: 1em; border: 3px solid #000; background: #fff; color: #000
}
dialog:not([open]) { display: none }
/* The runtime sets data-modal for showModal(), and puts the dark sheet with the next lower z-index
   behind the dialog. */
dialog[data-modal] {
  position: fixed; top: 0; bottom: 0; max-width: 92%; max-height: 92%; overflow: auto;
  z-index: 2147483601
}
)";

static document::ptr create_empty_document(document_container &container) {
  return document::createFromString("<p>", &container);
}

const std::shared_ptr<css> &PageStyles::browser_sheet() {
  if (!browser_sheet_) {
    browser_sheet_ = std::make_shared<css>();
    browser_sheet_->parse_css_stylesheet<std::string>(std::string(master_css) + BROWSER_RULES, "",
                                                      create_empty_document(container_));
    browser_sheet_->sort_selectors();
  }
  return browser_sheet_;
}

void PageStyles::set_page_css(const char *text, unsigned size) {
  page_sheet_document_ = create_empty_document(container_);
  page_sheet_ = std::make_shared<css>();
  // litehtml takes one ready-made sheet besides the browser's: the user's. With this scope its
  // rules count as the page's own.
  page_sheet_->set_cascade_scope(cascade_scope_author);
  page_sheet_->parse_css_stylesheet<std::string>(std::string(text, size), "", page_sheet_document_);
  page_sheet_->sort_selectors();
  page_sheet_document_->media_changed();
}

void PageStyles::media_changed() {
  if (page_sheet_document_) {
    page_sheet_document_->media_changed();
  }
}
