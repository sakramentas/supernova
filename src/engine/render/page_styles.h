// SPDX-License-Identifier: MIT
//
// The style sheets of a page and the browser's own one. Reading CSS is slow, a page can have
// megabytes of it, and it is laid out anew at each of its changes. So every sheet is read once,
// however the others change around it.
//
// The runtime hands over the text of a sheet once and speaks of it by number from then on. Within
// the memory of the scripts, which is limited, there is no copy.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <litehtml.h>

class PageStyles {
public:
  // A sheet that counts, where its media query holds. An empty query always holds.
  struct ShownSheet {
    int number;
    std::string media;

    bool operator==(const ShownSheet &other) const {
      return number == other.number && media == other.media;
    }
  };

  // The container has to live as long as this object.
  explicit PageStyles(litehtml::document_container &container) : container_(container) {}

  // How elements look when no style sheet says anything about them.
  const std::shared_ptr<litehtml::css> &browser_sheet();

  // Keeps the text of a sheet, which has gone through modern() of engine/css_compat.h already.
  // Returns its number, or 0 if the page has too much CSS already. There is no sheet 0, but it can
  // be shown like any other.
  int add_sheet(std::string text);

  // No element of the page has this sheet any more.
  void drop_sheet(int number);

  // From now on these sheets count. Of two rules of equal weight the one in the later sheet wins.
  void show_sheets(std::vector<ShownSheet> sheets) { shown_ = std::move(sheets); }

  // Another page begins.
  void forget_page();

  // The rules of the sheets that are shown. Reads those that have not been read yet.
  const std::shared_ptr<litehtml::css> &page_sheet();

  // Lengths are read with another zoom from now on.
  void zoom_changed();

  // The window has another size: @media rules may hold now that did not before.
  void media_changed();

private:
  void forget_rules();
  // Takes the rules out that are not shown any more and puts the others into their new order.
  // Returns for each sheet that is shown whether its rules are there.
  std::vector<bool> keep_known_rules();
  void read_sheet(const ShownSheet &sheet);

  litehtml::document_container &container_;
  std::shared_ptr<litehtml::css> browser_sheet_;

  std::map<int, std::string> texts_;
  size_t text_size_ = 0;
  int last_number_ = 0;
  std::vector<ShownSheet> shown_;

  // The rules of `read_`, one part of the css object for each sheet.
  std::shared_ptr<litehtml::css> page_sheet_;
  std::vector<ShownSheet> read_;
  // How many sheets have been taken out since the rules were read from the beginning.
  int taken_out_ = 0;
  // litehtml reads a sheet only for some document, and that one keeps the state of its @media
  // rules.
  litehtml::document::ptr page_sheet_document_;
};
