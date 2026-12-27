// SPDX-License-Identifier: MIT
//
// "Find in page": looks for words in the text of the document and tells where they stand. Capitals,
// accents and line ends make no difference.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include <litehtml.h>

class TextFinder {
public:
  // A part of a match: a match that goes over the end of a line has several.
  struct Mark {
    litehtml::position box; // in the page
    bool is_current;        // of the match that a person looks at
  };

  // Looks for these words in the document; "" ends the search. The first match at or below the
  // page's line `top` becomes the current one.
  void find(const std::string &words, const litehtml::element::ptr &root, float top);

  bool is_active() const { return !words_.empty(); }

  // Goes `steps` matches further, and from the last one to the first.
  void step(int steps);

  int count() const { return (int)matches_.size(); }

  // 0 is the first match; -1 if there are none.
  int current() const { return current_; }

  // The page has another document, or it has been laid out anew: looks for the same words again.
  void set_document(const litehtml::element::ptr &root);
  // The present one is about to go.
  void forget_document();

  // Something that scrolls within the page has moved.
  void content_moved() { are_marks_stale_ = true; }

  const std::vector<Mark> &marks();

  // Scrolls the elements around the current match so that it can be seen in them, and gives its
  // place in the page. False if there is no match.
  bool bring_into_view(litehtml::position &box);

private:
  using element_ptr = litehtml::element::ptr;

  // Letters first..end - 1 of letters_.
  struct Match {
    size_t first, end;
  };

  // Where a letter comes from: elements_[element], from this byte of its text on.
  struct Origin {
    uint32_t element;
    uint32_t offset;
  };

  void collect_text(const element_ptr &element);
  void add_text(const element_ptr &element);
  void add_separator(char32_t separator);
  void look_for_words();
  // The lines of a match. Empty if nothing of it can be seen. `after_scrolling`: also what one
  // would see after scrolling within the page.
  std::vector<litehtml::position> boxes_of(const Match &match, bool after_scrolling) const;
  static litehtml::position box_of_letters(const element_ptr &element, size_t from, size_t to);

  std::u32string words_;

  // The text of the page as the search sees it: folded, with one space between words and
  // BLOCK_END where a word cannot go on.
  std::u32string letters_;
  std::vector<Origin> origins_; // of each letter
  std::vector<element_ptr> elements_;

  std::vector<Match> matches_;
  int current_ = -1;

  std::vector<Mark> marks_;
  bool are_marks_stale_ = false;
};
