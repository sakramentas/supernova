// SPDX-License-Identifier: MIT
#include "engine/render/page_styles.h"

using namespace litehtml;

static const size_t MAX_TEXT_SIZE = 8 << 20;

// The runtime's own sheet has one layer, render.js.
static const size_t OWN_LAYERS = 1;
static const int MAX_TAKEN_OUT = 50;

// These rules follow litehtml's own ones.
static const char BROWSER_RULES[] = R"(
/* Controls are larger than on a desk, since they are for fingers. */
input, select, textarea, button { font-size: 18px }
body { font-family: Inter }

address, details, main, search { display: block }
address { font-style: italic }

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

int PageStyles::add_sheet(std::string text) {
  if (text_size_ + text.size() > MAX_TEXT_SIZE) {
    return 0;
  }
  text_size_ += text.size();
  texts_[++last_number_] = std::move(text);
  return last_number_;
}

void PageStyles::drop_sheet(int number) {
  const auto found = texts_.find(number);
  if (found != texts_.end()) {
    text_size_ -= found->second.size();
    texts_.erase(found);
  }
}

void PageStyles::forget_page() {
  texts_.clear();
  text_size_ = 0;
  shown_.clear();
  forget_rules();
}

void PageStyles::forget_rules() {
  page_sheet_.reset();
  page_sheet_document_.reset();
  read_.clear();
  taken_out_ = 0;
}

const std::shared_ptr<css> &PageStyles::page_sheet() {
  if (page_sheet_ && read_ == shown_) {
    return page_sheet_;
  }
  const std::vector<bool> is_known = keep_known_rules();
  if (!page_sheet_) {
    page_sheet_document_ = create_empty_document(container_);
    page_sheet_ = std::make_shared<css>();
    // litehtml takes one ready-made sheet besides the browser's: the user's. With this scope its
    // rules count as the page's own.
    page_sheet_->set_cascade_scope(cascade_scope_author);
  }
  for (size_t place = 0; place < shown_.size(); place++) {
    if (!is_known[place]) {
      page_sheet_->begin_part((int)place);
      read_sheet(shown_[place]);
    }
  }
  read_ = shown_;
  page_sheet_->sort_selectors();
  page_sheet_document_->media_changed();
  return page_sheet_;
}

std::vector<bool> PageStyles::keep_known_rules() {
  std::vector<bool> is_known(shown_.size());
  std::vector<int> new_places(read_.size(), -1);
  bool only_adds = true;
  for (size_t old = 0; old < read_.size(); old++) {
    for (size_t place = 0; place < shown_.size(); place++) {
      if (!is_known[place] && shown_[place] == read_[old]) {
        new_places[old] = (int)place;
        is_known[place] = true;
        break;
      }
    }
    only_adds = only_adds && new_places[old] == (int)old;
    taken_out_ += new_places[old] < 0;
  }
  if (only_adds || !page_sheet_) {
    return is_known;
  }
  // The layers of the page count in the order in which they were read. And of a sheet that is taken
  // out some things stay behind.
  if (page_sheet_->layer_count() > OWN_LAYERS || taken_out_ > MAX_TAKEN_OUT) {
    forget_rules();
    return std::vector<bool>(shown_.size());
  }
  page_sheet_->renumber_parts(new_places);
  return is_known;
}

void PageStyles::read_sheet(const ShownSheet &sheet) {
  const auto found = texts_.find(sheet.number);
  if (found == texts_.end()) {
    return;
  }
  const std::string &text = found->second;
  if (sheet.media.empty()) {
    page_sheet_->parse_css_stylesheet<std::string>(text, "", page_sheet_document_);
  } else {
    page_sheet_->parse_css_stylesheet<std::string>("@media " + sheet.media + "{" + text + "}", "",
                                                   page_sheet_document_);
  }
}

void PageStyles::zoom_changed() {
  browser_sheet_.reset();
  forget_rules();
}

void PageStyles::media_changed() {
  if (page_sheet_document_) {
    page_sheet_document_->media_changed();
  }
}
