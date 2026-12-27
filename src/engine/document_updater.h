/* SPDX-License-Identifier: MIT
 *
 * Brings the page's document from the runtime to the View, and decides when.
 *
 * The runtime keeps the DOM. Changes to simple words can update the existing layout. Other changes
 * send a fresh HTML snapshot which the View parses and lays out. That is the most expensive step of
 * all, so it waits while somebody is typing, and a page that changes all the time gets only a part
 * of the processor's time.
 */
#pragma once

#include <cstddef>

#include "abi/engine_api.h"
#include "engine/page.h"
#include "engine/page_presenter.h"
#include "engine/script/script_context.h"
#include "engine/view.h"
#include "engine/work_limit.h"

class DocumentUpdater {
public:
  DocumentUpdater(const EngineHost &host, View &view, Page &page, PagePresenter &presenter,
                  ScriptContext &script, const WorkLimit &work_limit)
      : host_(host), view_(view), page_(page), presenter_(presenter), script_(script),
        work_limit_(work_limit) {}

  /* Asks the runtime for changes and lays them out at once. Scripts that ask for a size or a
   * position need that. */
  void update();

  /* The same if it is time for it. Returns false if it has to wait. */
  bool update_if_due();

  /* Nothing of the page has been laid out so far. */
  bool is_waiting_for_first_layout() const { return page_.last_layout_at == 0; }

  /* The runtime's answer to update(): the whole document. */
  void set_html(const char *html, size_t size);

  /* An image that the View wanted. data: the file, or nullptr if there is none */
  void set_image(const char *url, const void *data, size_t size);

  /* ---- when ---- */

  /* A key was pressed. The letter is on the screen already; the page follows in the next pause. */
  void wait_for_typing_pause();
  void end_typing_pause();
  /* A tap should show its effect at once. */
  void update_without_delay();

  /* ---- for EngineApi.stats, in milliseconds ---- */

  unsigned last_parse_ms() const { return last_parse_ms_; }

  unsigned last_layout_ms() const { return last_layout_ms_; }

private:
  void lay_out_new_document();
  void lay_out();
  void request_images();

  const EngineHost &host_;
  View &view_;
  Page &page_;
  PagePresenter &presenter_;
  ScriptContext &script_;
  const WorkLimit &work_limit_;

  bool is_updating_ = false;
  unsigned last_parse_ms_ = 0;
  unsigned last_layout_ms_ = 0;
};
