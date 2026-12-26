// SPDX-License-Identifier: MIT
//
// The two style sheets of a document: the browser's own rules and those of the page. Reading CSS is
// slow and a page is laid out anew at each of its changes, so both are kept ready-made.
#pragma once
#include <memory>

#include <litehtml.h>

class PageStyles {
public:
  // The container has to live as long as this object.
  explicit PageStyles(litehtml::document_container &container) : container_(container) {}

  // How elements look when no style sheet says anything about them.
  const std::shared_ptr<litehtml::css> &browser_sheet();

  // The rules of the page, null as long as there are none.
  const std::shared_ptr<litehtml::css> &page_sheet() const { return page_sheet_; }

  // All style sheets of the page as one text. It has gone through modern() of
  // engine/css_compat.h already.
  void set_page_css(const char *css, unsigned size);

  // The window has another size: @media rules may hold now that did not before.
  void media_changed();

private:
  litehtml::document_container &container_;
  std::shared_ptr<litehtml::css> browser_sheet_;
  std::shared_ptr<litehtml::css> page_sheet_;
  // litehtml reads a sheet only for some document, and that one keeps the state of its @media
  // rules.
  litehtml::document::ptr page_sheet_document_;
};
