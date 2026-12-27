// SPDX-License-Identifier: MIT
#include "engine/render/text_finder.h"

#include <algorithm>
#include <cmath>

#include <litehtml/render_item.h>

#include "engine/render/drawing.h"
#include "engine/text/fold.h"
#include "engine/text/utf8.h"

using namespace litehtml;

static const char32_t SPACE = U' ';
static const char32_t BLOCK_END = U'\n';

// Nobody goes through more of them, and each one costs time with every new layout.
static const size_t MAX_MATCHES = 999;

// What is smaller than this on the screen is meant for programs that read the page aloud.
static const float MIN_VISIBLE_SIZE = 2;

// ---- what to look for ----

static std::u32string folded_words(const std::string &text) {
  std::u32string words;
  for (const char *rest = text.c_str(); *rest;) {
    const unsigned letter = fold_letter(utf8_next(rest));
    const bool is_needless_space = letter == SPACE && (words.empty() || words.back() == SPACE);
    if (letter && !is_needless_space) {
      words += (char32_t)letter;
    }
  }
  if (!words.empty() && words.back() == SPACE) {
    words.pop_back();
  }
  return words;
}

void TextFinder::find(const std::string &text, const element::ptr &root, float top) {
  words_ = folded_words(text);
  if (words_.empty()) {
    forget_document();
  } else if (elements_.empty() && root) {
    collect_text(root);
  }
  look_for_words();
  current_ = matches_.empty() ? -1 : 0;
  for (size_t i = 0; i < matches_.size(); i++) {
    if ((float)boxes_of(matches_[i], true).front().y >= top) {
      current_ = (int)i;
      break;
    }
  }
}

void TextFinder::step(int steps) {
  if (!matches_.empty()) {
    const int last = count();
    current_ = ((current_ + steps) % last + last) % last;
    are_marks_stale_ = true;
  }
}

// ---- the text of the page ----

void TextFinder::forget_document() {
  letters_.clear();
  origins_.clear();
  elements_.clear();
  matches_.clear();
  marks_.clear();
}

void TextFinder::set_document(const element::ptr &root) {
  if (!is_active()) {
    return;
  }
  forget_document();
  if (root) {
    collect_text(root);
  }
  look_for_words();
  current_ = std::min(std::max(current_, 0), count() - 1);
}

void TextFinder::collect_text(const element::ptr &element) {
  if (element->is_text()) {
    add_text(element);
    return;
  }
  if (element->is_break()) {
    add_separator(SPACE);
    return;
  }
  const bool is_part_of_line = element->css().get_display() == display_inline;
  if (!is_part_of_line) {
    add_separator(BLOCK_END);
  }
  for (const auto &child : element->children()) {
    collect_text(child);
  }
  if (!is_part_of_line) {
    add_separator(BLOCK_END);
  }
}

// The end of a block counts more than a space.
void TextFinder::add_separator(char32_t separator) {
  if (letters_.empty()) {
    return;
  }
  if (letters_.back() == SPACE && separator == BLOCK_END) {
    letters_.back() = BLOCK_END;
  } else if (letters_.back() != SPACE && letters_.back() != BLOCK_END) {
    const uint32_t last_element = origins_.back().element;
    letters_ += separator;
    origins_.push_back({last_element, (uint32_t)elements_[last_element]->rendered_text()->size()});
  }
}

void TextFinder::add_text(const element::ptr &element) {
  const std::string *text = element->rendered_text();
  const auto item = element->get_render_item();
  if (!text || !item || element->css().get_visibility() != visibility_visible) {
    return;
  }
  const auto index = (uint32_t)elements_.size();
  elements_.push_back(element);
  for (const char *rest = text->c_str(); *rest;) {
    const auto offset = (uint32_t)(rest - text->c_str());
    const unsigned c = utf8_next(rest);
    const unsigned letter = c == '\n' || c == '\t' ? SPACE : fold_letter(c);
    const bool follows_space =
        letters_.empty() || letters_.back() == SPACE || letters_.back() == BLOCK_END;
    if (letter && !(letter == SPACE && follows_space)) {
      letters_ += (char32_t)letter;
      origins_.push_back({index, offset});
    }
  }
}

// ---- matches ----

void TextFinder::look_for_words() {
  matches_.clear();
  are_marks_stale_ = true;
  if (words_.empty()) {
    return;
  }
  size_t at = letters_.find(words_);
  while (at != std::u32string::npos && matches_.size() < MAX_MATCHES) {
    const Match match = {at, at + words_.size()};
    if (!boxes_of(match, true).empty()) {
      matches_.push_back(match);
    }
    at = letters_.find(words_, match.end);
  }
}

static position intersection(const position &a, const position &b) {
  const float left = std::max((float)a.x, (float)b.x);
  const float top = std::max((float)a.y, (float)b.y);
  const float right = std::min((float)a.right(), (float)b.right());
  const float bottom = std::min((float)a.bottom(), (float)b.bottom());
  return position(left, top, std::max(0.f, right - left), std::max(0.f, bottom - top));
}

static position mapped(const transform_matrix &matrix, const position &box) {
  double left = INFINITY;
  double top = INFINITY;
  double right = -INFINITY;
  double bottom = -INFINITY;
  for (const double x : {(double)(float)box.x, (double)(float)box.right()}) {
    for (const double y : {(double)(float)box.y, (double)(float)box.bottom()}) {
      const double new_x = matrix.xx * x + matrix.xy * y + matrix.x0;
      const double new_y = matrix.yx * x + matrix.yy * y + matrix.y0;
      left = std::min(left, new_x);
      right = std::max(right, new_x);
      top = std::min(top, new_y);
      bottom = std::max(bottom, new_y);
    }
  }
  return position((float)left, (float)top, (float)(right - left), (float)(bottom - top));
}

// Moves the box to where the item's transform shows it.
static void apply_transform(render_item &item, position &box) {
  if (!item.has_transform()) {
    return;
  }
  const position place = item.get_placement();
  transform_matrix matrix;
  if (item.has_paint_transform()) {
    if (item.compute_paint_transform(place.x - item.pos().x, place.y - item.pos().y, matrix)) {
      box = mapped(matrix, box);
    }
    return;
  }
  // Only shifts, which litehtml keeps apart.
  position outside;
  if (get_border_box(item.src_el(), outside)) {
    for (const auto &shift : item.src_el()->css().get_transform()) {
      box.x += shift.tx.calc_percent(outside.width);
      box.y += shift.ty.calc_percent(outside.height);
    }
  }
}

static bool hides_overflow(overflow value) {
  return value != overflow_visible;
}

// Of the box, what the elements around it leave. Empty if it cannot be seen at all.
static position visible_part(const element::ptr &element, position box, bool after_scrolling) {
  for (auto around = element->parent(); around; around = around->parent()) {
    const auto item = around->get_render_item();
    // What the page itself has too much, the window scrolls.
    const auto parent = around->parent();
    const bool is_page = !parent || !parent->parent();
    if (!item) {
      continue;
    }
    const bool can_scroll = item->can_scroll_vertically() || item->can_scroll_horizontally();
    const bool hides = hides_overflow(around->css().get_overflow_x()) ||
                       hides_overflow(around->css().get_overflow_y());
    position area;
    if (!is_page && hides && !(can_scroll && after_scrolling) && get_border_box(around, area)) {
      box = intersection(box, area);
    }
    apply_transform(*item, box);
  }
  // The window does not scroll to the sides, so pages put there what is not to be seen yet.
  position window;
  element->get_document()->container()->get_viewport(window);
  box = intersection(box, position(0, box.y, window.width, box.height));
  const bool is_visible =
      (float)box.width >= MIN_VISIBLE_SIZE && (float)box.height >= MIN_VISIBLE_SIZE;
  return is_visible ? box : position();
}

// Bytes `from` to `to` of the element's text, as high as its letters are and not as its line.
position TextFinder::box_of_letters(const element::ptr &element, size_t from, size_t to) {
  const std::string &text = *element->rendered_text();
  const auto container = element->get_document()->container();
  const uint_ptr font = element->css().get_font();
  const auto &metrics = element->css().get_font_metrics();
  const float left = container->text_width(text.substr(0, from).c_str(), font);
  const float right = container->text_width(text.substr(0, to).c_str(), font);
  const float height = (float)metrics.ascent + (float)metrics.descent;
  position box = element->get_render_item()->get_placement();
  box.x += left;
  box.width = right - left;
  box.y += ((float)box.height - height) / 2;
  box.height = height;
  return box;
}

// The words of a line, and the spaces between them, become one box.
static bool goes_on_in_line(const position &last, const position &next) {
  return fabsf((float)last.y - (float)next.y) < 1 && (float)next.x >= (float)last.x &&
         (float)next.x - (float)last.right() < 1;
}

std::vector<position> TextFinder::boxes_of(const Match &match, bool after_scrolling) const {
  std::vector<position> boxes;
  for (size_t at = match.first; at < match.end;) {
    const Origin first = origins_[at];
    const auto &element = elements_[first.element];
    while (at < match.end && origins_[at].element == first.element) {
      at++;
    }
    const auto item = element->get_render_item();
    if (!item || item->skip()) {
      continue; // a space at the end of a line
    }
    const bool goes_on = at < origins_.size() && origins_[at].element == first.element;
    const size_t end = goes_on ? origins_[at].offset : element->rendered_text()->size();
    const position box =
        visible_part(element, box_of_letters(element, first.offset, end), after_scrolling);
    if (box.empty()) {
      continue;
    }
    if (!boxes.empty() && goes_on_in_line(boxes.back(), box)) {
      boxes.back().width = box.right() - boxes.back().x;
    } else {
      boxes.push_back(box);
    }
  }
  return boxes;
}

// ---- marks ----

const std::vector<TextFinder::Mark> &TextFinder::marks() {
  if (are_marks_stale_) {
    are_marks_stale_ = false;
    marks_.clear();
    for (size_t i = 0; i < matches_.size(); i++) {
      for (const position &box : boxes_of(matches_[i], false)) {
        marks_.push_back({box, (int)i == current_});
      }
    }
  }
  return marks_;
}

bool TextFinder::bring_into_view(position &box) {
  if (current_ < 0) {
    return false;
  }
  const Match &match = matches_[(size_t)current_];
  const auto boxes = [&] { return boxes_of(match, true); };
  for (auto around = elements_[origins_[match.first].element]->parent(); around;
       around = around->parent()) {
    const auto item = around->get_render_item();
    if (item && item->can_scroll_vertically()) {
      const position window = item->get_placement();
      const position target = boxes().front();
      if (target.y < window.y || target.bottom() > window.bottom()) {
        item->v_scroll(target.y + target.height / 2 - window.y - window.height / 2);
        are_marks_stale_ = true;
      }
    }
  }
  box = boxes().front();
  return true;
}
