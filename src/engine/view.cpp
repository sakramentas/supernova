// SPDX-License-Identifier: MIT
#include "engine/view.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

#include <litehtml/render_item.h>
#include <litehtml/el_text.h>
#include "image_fit.h" // from litehtml's sources

#include "engine/render/drawing.h"

using namespace litehtml;

static const int BAND_LINES = BandCache::BAND_LINES;

// ---- the document ----

void View::resize(int new_width, int new_height) {
  if (new_width == width && new_height == height) {
    return;
  }
  width = new_width;
  height = new_height;
  painter_.resize(width, height);
  styles_.media_changed();
  // The window, and three quarters of its height above and below.
  bands_.resize(width, (height / BAND_LINES + 2) * 5 / 2);
  bands_.page_changed();
  invalidate();
}

void View::set_zoom(float zoom) {
  if (zoom == zoom_) {
    return;
  }
  remember_middle();
  zoom_ = zoom;
  painter_.set_zoom(zoom);
  absolute_length_scale = zoom;
  styles_.zoom_changed();
}

void View::set_html(const char *html, unsigned size) {
  const auto &browser_sheet = styles_.browser_sheet();
  remember_inner_scrolling();
  elements_.clear();
  finder_.forget_document();
  videos_.clear();
  wanted_images.clear();
  node_count = 0;
  layers_.clear();
  painter_.set_pass(nullptr);
  has_fixed_elements_ = false;
  bands_.page_changed();
  document_zoom_ = zoom_;
  doc_.reset(); // before the new one, since they may be large
  images_.begin_document();
  const estring text(std::string(html, size), encoding::utf_8, confidence::certain);
  doc_ = document::createFromString(text, &painter_, browser_sheet, styles_.page_sheet());
  if (doc_->root()) {
    register_elements(doc_->root());
  }
}

void View::register_elements(const element::ptr &element) {
  node_count++;
  layers_.consider(element);
  if (element->css().get_position() == element_position_fixed ||
      element->css().get_position() == element_position_sticky) {
    has_fixed_elements_ = true;
  }
  if (const char *node = element->get_attr("data-n")) {
    elements_[atoi(node)] = element;
  }
  for (const auto &child : element->children()) {
    register_elements(child);
  }
}

element::ptr View::find_element(int node) const {
  const auto entry = elements_.find(node);
  return entry == elements_.end() ? nullptr : entry->second.lock();
}

void View::remember_inner_scrolling() {
  for (const auto &[node, weak_element] : elements_) {
    const auto element = weak_element.lock();
    const auto item = element ? element->get_render_item() : nullptr;
    const float top = item ? (float)item->get_scroll_top() : 0;
    if (top > 0) {
      inner_scroll_tops_[node] = top * zoom_ / document_zoom_;
    }
  }
}

void View::remember_middle() {
  const float y = (float)height / 2;
  float box[4]; // x, y, width, height
  middle_.node = scroll_top > 0 ? node_at((float)width / 2, y) : 0;
  if (middle_.node && node_box(middle_.node, box) && box[3] > 0) {
    middle_.share = (y - box[1]) / box[3];
  } else {
    middle_.node = 0;
  }
}

void View::return_to_middle() {
  float box[4];
  if (middle_.node && node_box(middle_.node, box)) {
    scroll_to(scroll_top + box[1] + box[3] * middle_.share - (float)height / 2);
  }
  middle_.node = 0;
}

void View::layout() {
  if (!doc_) {
    return;
  }
  layout_was_stopped = false;
  layers_.scroll(0);
  doc_->render(width);
  layout_is_incomplete_ = layout_was_stopped;
  for (const auto &[node, top] : inner_scroll_tops_) {
    const auto element = find_element(node);
    if (const auto item = element ? element->get_render_item() : nullptr) {
      item->v_scroll(top);
    }
  }
  inner_scroll_tops_.clear();
  layers_.layout(width, height, scroll_top);
  finder_.set_document(doc_->root());
  bands_.page_changed();
  scroll_to(scroll_top); // the page may have become shorter
  return_to_middle();
}

// A panning surface often changes just two inline pixel offsets. Reuse the parsed styles
// and DOM, but let layout recompute positioned descendants, clipping, bounds and hit testing.
// Decline the entire batch if any previously cascaded value differed from its inline value.
bool View::move_boxes(const std::vector<Movement> &moves) {
  if (!doc_ || layout_is_incomplete_ || document_zoom_ != 1 || zoom_ != 1 || finder_.is_active()) {
    return false;
  }
  std::vector<element_ptr> elements;
  elements.reserve(moves.size());
  for (const auto &move : moves) {
    auto el = find_element(move.node);
    if (!el || !el->get_render_item() || el->css().get_position() != element_position_absolute) {
      return false;
    }
    const auto &offsets = el->css().get_offsets();
    if (offsets.left.is_predefined() || offsets.top.is_predefined() ||
        !offsets.right.is_predefined() || !offsets.bottom.is_predefined() ||
        offsets.left.units() != css_units_px || offsets.top.units() != css_units_px ||
        offsets.left.val() != move.old_left || offsets.top.val() != move.old_top) {
      return false;
    }
    elements.push_back(el);
  }
  for (size_t i = 0; i < elements.size(); i++) {
    auto &style = elements[i]->css();
    auto offsets = style.get_offsets();
    offsets.left = css_length(moves[i].left);
    offsets.top = css_length(moves[i].top);
    style.set_offsets(offsets);
  }
  doc_->invalidate_layout_cache();
  return true;
}

View::Change View::replace_words(const std::vector<std::pair<int, std::string>> &words) {
  if (!doc_ || layout_is_incomplete_ || finder_.is_active()) {
    return Change::Snapshot;
  }
  std::vector<el_text *> destinations;
  destinations.reserve(words.size());
  for (const auto &[node, word] : words) {
    auto parent = find_element(node);
    if (!parent || parent->children().size() != 1 || word.empty() || word.size() > 64) {
      return Change::Snapshot;
    }
    auto *text = dynamic_cast<el_text *>(parent->children().front().get());
    if (!text || !text->get_render_item() || !text->rendered_text()) {
      return Change::Snapshot;
    }
    const auto &old = *text->rendered_text();
    constexpr const char *ALNUM = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    if (old.empty() || old.find_first_not_of(ALNUM) != std::string::npos ||
        word.find_first_not_of(ALNUM) != std::string::npos) {
      return Change::Snapshot;
    }
    destinations.push_back(text);
  }
  // Validation precedes the first write. A failed transaction leaves the old tree untouched.
  bool resize = false;
  for (size_t i = 0; i < words.size(); ++i) {
    resize |= destinations[i]->replace_word(words[i].second);
  }
  layers_.invalidate();
  bands_.page_changed();
  if (resize) {
    doc_->invalidate_layout_cache();
  }
  return resize ? Change::Layout : Change::Paint;
}

bool View::set_image(const std::string &url, const void *data, unsigned size) {
  if (!images_.add(url, data, size)) {
    return false;
  }
  bands_.page_changed();
  if (doc_) {
    doc_->invalidate_layout_cache();
  }
  return true;
}

// ---- scrolling and touch ----

void View::scroll_to(float y) {
  const float last_top = document_height() - height + bottom_inset;
  const float new_top = std::max(0.f, roundf(std::min(y, last_top)));
  if (new_top != scroll_top) {
    scroll_top = new_top;
    times_scrolled++;
  }
  painter_.set_scroll_top(scroll_top);
  layers_.scroll(scroll_top);
}

bool View::scroll_by(float x, float y, float dy) {
  if (!doc_) {
    return false;
  }
  const scroll_values moved = doc_->on_scroll(0, dy, x, y + scroll_top, x, y);
  if ((float)moved.dy != 0) {
    finder_.content_moved();
    layers_.invalidate();
    bands_.page_changed();
    times_scrolled++;
    return true;
  }
  const float old_top = scroll_top;
  scroll_to(scroll_top + dy);
  return scroll_top != old_top;
}

int View::node_at(float x, float y) {
  if (!doc_ || !doc_->root_render()) {
    return 0;
  }
  const float page_y = y + scroll_top;
  auto element = doc_->root_render()->get_element_by_point(x, page_y, x, y, x, page_y, nullptr);
  for (; element; element = element->parent()) {
    if (const char *node = element->get_attr("data-n")) {
      return atoi(node);
    }
  }
  return 0;
}

bool View::element_box(const element::ptr &element, float out[4]) {
  position box;
  if (!get_border_box(element, box)) {
    return false;
  }
  out[0] = box.x;
  out[1] = (float)box.y - scroll_top;
  out[2] = box.width;
  out[3] = box.height;
  return true;
}

bool View::node_box(int node, float out[4]) {
  return element_box(find_element(node), out);
}

static bool is_pressable(const element::ptr &element) {
  const std::string tag = element->get_tagName();
  for (const char *pressable : {"a", "button", "select", "summary", "label"}) {
    if (tag == pressable) {
      return true;
    }
  }
  if ((tag == "input" && element->get_attr("type")) || element->get_attr("onclick")) {
    return true;
  }
  const char *role = element->get_attr("role");
  return role && !strcmp(role, "button");
}

element::ptr View::pressable_ancestor(int node) {
  auto element = find_element(node);
  while (element && !is_pressable(element)) {
    element = element->parent();
  }
  return element;
}

// ---- find in page ----

void View::find(const std::string &words) {
  if (!finder_.is_active()) {
    search_start_ = scroll_top;
  }
  finder_.find(words, doc_ ? doc_->root() : nullptr, search_start_);
  show_current_match();
}

void View::find_next(int steps) {
  finder_.step(steps);
  show_current_match();
  search_start_ = scroll_top;
}

void View::show_current_match() {
  bands_.page_changed();
  position box;
  if (!finder_.bring_into_view(box)) {
    return;
  }
  const float MARGIN = 40;
  const float visible_lines = (float)(height - bottom_inset);
  const float top = (float)box.y - scroll_top;
  const float bottom = (float)box.bottom() - scroll_top;
  if (top < MARGIN || bottom > visible_lines - MARGIN) {
    scroll_to((float)box.y + ((float)box.height - visible_lines) / 2);
  }
}

// ---- the playing video ----

void View::set_video(int node, int video_width, int video_height) {
  if (videos_.set_playing(node, video_width, video_height)) {
    bands_.page_changed();
  }
}

bool View::video_rect(int out[4], bool *controls, bool *audio_only) {
  const VideoPlace *place = videos_.find(videos_.playing_node());
  const auto element = find_element(videos_.playing_node());
  const auto item = element ? element->get_render_item() : nullptr;
  if (!item || !place) {
    return false;
  }
  *controls = place->has_controls;
  *audio_only = place->audio_only;
  position box = item->get_placement();
  box.y -= scroll_top;
  box.round();
  if (!place->audio_only && videos_.width()) {
    // As litehtml does it when it paints the picture, so that the video covers the key color.
    const litehtml::size picture((float)videos_.width(), (float)videos_.height());
    box = calc_object_fit_box(box, picture, element->css().get_object_fit(),
                              element->css().get_object_position());
  }
  out[0] = round_to_int(box.x);
  out[1] = round_to_int(box.y);
  out[2] = round_to_int(box.right()) - out[0];
  out[3] = round_to_int(box.bottom()) - out[1];
  return out[2] > 0 && out[3] > 0;
}

// ---- painting ----

// The first band behind the page's line `line`.
static int band_end(int line) {
  return (line + BAND_LINES - 1) / BAND_LINES;
}

bool View::paint(unsigned short *out, unsigned stride, int lines, int *from, int *to) {
  if (lines <= 0) {
    return false;
  }
  const int top = (int)scroll_top;
  painter_.set_page(doc_.get(), scroll_top);
  if (layers_.prepare(painter_, !finder_.is_active())) {
    invalidate();
    bands_.page_changed();
  }
  painter_.set_pass(layers_.pass());
  if (has_fixed_elements_ && !layers_.independent() && top != shown_top_) {
    bands_.page_changed(); // what stays in its place in the window moves over the page
  }
  std::vector<int> drawn;
  bands_drawn += bands_.update(top / BAND_LINES, band_end(top + lines), &drawn);

  int first_new = lines;
  int last_new = 0;
  if (top != shown_top_ || lines > shown_lines_) {
    first_new = 0;
    last_new = lines;
  } else {
    for (int band : drawn) {
      first_new = std::min(first_new, std::max(0, band * BAND_LINES - top));
      last_new = std::max(last_new, std::min(lines, (band + 1) * BAND_LINES - top));
    }
  }
  shown_top_ = top;
  shown_lines_ = lines;
  copy_lines(out, stride, first_new, last_new);
  *from = first_new;
  *to = last_new;
  return first_new < last_new;
}

void View::copy_lines(unsigned short *out, unsigned stride, int from, int to) {
  for (int y = std::max(0, from); y < std::min(to, shown_lines_); y++) {
    if (const unsigned short *line = bands_.line(y + shown_top_)) {
      memcpy(out + (size_t)y * stride, line, (size_t)width * sizeof *line);
    }
  }
  layers_.composite(out, stride, std::max(0, from), std::min(to, shown_lines_));
}

bool View::paint_ahead() {
  if (!doc_ || (has_fixed_elements_ && !layers_.independent())) {
    return false; // with fixed elements the bands would be outdated with the next step
  }
  const int BANDS_PER_CALL = 4;
  const int top = (int)scroll_top;
  const int window_first = top / BAND_LINES;
  const int window_end = band_end(top + height);
  const int page_end = (int)((document_height() + BAND_LINES - 1) / BAND_LINES);
  // So many bands fit into the cache on each side of the window.
  const int reach = (bands_.capacity() - (window_end - window_first)) / 2 - 1;
  const int first = std::max(0, window_first - reach);
  const int end = std::min(page_end, window_end + reach);
  painter_.set_page(doc_.get(), scroll_top);
  for (int band = window_end; band < end; band++) {
    if (!bands_.is_current(band)) {
      bands_drawn += bands_.update(band, std::min(band + BANDS_PER_CALL, end), nullptr);
      return true;
    }
  }
  for (int band = window_first - 1; band >= first; band--) {
    if (!bands_.is_current(band)) {
      bands_drawn += bands_.update(std::max(band + 1 - BANDS_PER_CALL, first), band + 1, nullptr);
      return true;
    }
  }
  return false;
}

// Places are rounded a little differently at another scroll position, so a smoothed edge may be off
// by a step or two of the screen's colors without being outdated.
static bool looks_different(unsigned a, unsigned b) {
  const int red = abs((int)(a >> 11) - (int)(b >> 11));
  const int green = abs((int)(a >> 5 & 63) - (int)(b >> 5 & 63));
  const int blue = abs((int)(a & 31) - (int)(b & 31));
  return red > 2 || green > 4 || blue > 2;
}

int View::count_wrong_pixels(const unsigned short *pixels, unsigned stride, int lines) {
  BandCache fresh(painter_);
  fresh.resize(width, bands_.capacity());
  const int top = (int)scroll_top;
  painter_.set_page(doc_.get(), scroll_top);
  painter_.set_pass(nullptr);
  fresh.update(top / BAND_LINES, band_end(top + lines), nullptr);
  painter_.set_pass(layers_.pass());
  int wrong_lines = 0;
  for (int y = 0; y < lines; y++) {
    const unsigned short *shown = pixels + (size_t)y * stride;
    const unsigned short *expected = fresh.line(top + y);
    bool is_wrong = false;
    for (int x = 0; x < width; x++) {
      is_wrong |= looks_different(shown[x], expected[x]);
    }
    wrong_lines += is_wrong;
  }
  return wrong_lines;
}
