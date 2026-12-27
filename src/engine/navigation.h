/* SPDX-License-Identifier: MIT
 *
 * The way from page to page: asks the host for the next one, keeps the history for the way back,
 * and shows the address and the progress in the toolbar.
 *
 * Some addresses are not opened themselves. One of our own pages (src/pages) comes in their place:
 * the player page for a media file, and an explanation for streaming services whose videos cannot
 * play here.
 */
#pragma once

#include <string>
#include <vector>

#include "abi/engine_api.h"
#include "engine/internal_pages.h"
#include "engine/page.h"
#include "engine/site_settings.h"
#include "engine/ui/shell.h"
#include "engine/view.h"

class Navigation {
public:
  Navigation(const EngineHost &host, Shell &shell, View &view, Page &page,
             SiteSettingsStore &site_settings)
      : host_(host), shell_(shell), view_(view), page_(page), site_settings_(site_settings) {}

  /* The start page, or the site of a site app. */
  void set_home(const std::string &url) { home_ = url; }

  const std::string &home() const { return home_; }

  /* ---- asking for a page. The present one stays until the next has come ---- */

  /* post_body: the data of a submitted form, or nullptr */
  void open(const std::string &url, const char *post_body = nullptr);
  void open_home();
  void reload();
  /* The present page is not kept in the history. */
  void open_in_place(const std::string &url);
  /* Returns false if there are not so many pages in the history. */
  bool go_back(int pages);

  /* Forgets the page that was asked for. */
  void stop();

  bool is_waiting_for_page() const { return awaited_serial_ != 0; }

  /* ---- a page has come ---- */

  /* False if the answer is to an earlier question: loading was stopped or another page is wanted
   * by now. */
  bool is_awaited(int serial) const { return serial == awaited_serial_; }

  /* The answer to the awaited question is a media file, though its address did not say so. */
  void open_media_page(const char *url);

  /* What is to be known about the page that has come. */
  struct Arrival {
    /* The address to show. */
    std::string url;
    /* It is one of our own pages in the place of this address. */
    bool is_stand_in = false;
    float scroll_top_to_restore = 0;
  };

  /* Puts the present page into the history, or takes some out if this was a way back. */
  Arrival arrive(const char *url, bool is_error_page);

  /* ---- the toolbar ---- */

  void update_toolbar();
  void update_progress();

private:
  struct HistoryEntry {
    std::string url;
    float scroll_top; /* in pixels of CSS */
  };

  /* What the awaited page does to the history; a positive number is so many pages back. */
  enum { ADD_TO_HISTORY = 0, KEEP_HISTORY = -1 };

  void request(const std::string &url, int history_step, const char *post_body = nullptr);
  bool needs_explanation(const std::string &url);

  const EngineHost &host_;
  Shell &shell_;
  View &view_;
  Page &page_;
  SiteSettingsStore &site_settings_;

  std::string home_ = HOME_PAGE;
  std::vector<HistoryEntry> history_;

  int last_serial_ = 0;
  /* 0: no page is awaited */
  int awaited_serial_ = 0;
  int history_step_ = ADD_TO_HISTORY;
  /* The address whose place one of our pages takes, or "". */
  std::string represented_url_;

  std::vector<const char *> explained_services_;
};
