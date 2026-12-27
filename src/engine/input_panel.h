/* SPDX-License-Identifier: MIT
 *
 * What the keyboard and the lists of the Shell mean for the page: the text that is entered goes to
 * the page's scripts, and the page makes room for the panel, so that the field in use can be seen.
 */
#pragma once

#include <string>
#include <vector>

#include "abi/engine_api.h"
#include "engine/document_updater.h"
#include "engine/page.h"
#include "engine/page_area.h"
#include "engine/script/script_context.h"
#include "engine/ui/shell.h"
#include "engine/view.h"

class InputPanel {
public:
  InputPanel(const EngineHost &host, Shell &shell, View &view, Page &page, PageArea &page_area,
             ScriptContext &script, DocumentUpdater &document)
      : host_(host), shell_(shell), view_(view), page_(page), page_area_(page_area),
        script_(script), document_(document) {}

  /* ---- the page opens and closes it. node: the number of the field in the page ---- */

  void open_keyboard(InputKind kind, const char *value, const char *hint, int node);
  void open_list(const std::vector<std::string> &labels, int chosen, int node);

  /* The field is not in use any more. A keyboard that belongs to the browser itself stays. */
  void close_for_page();

  /* Closes whatever is open. The page does not hear of it. */
  void close();

  /* The same because the app leaves the screen. The page hears of it. */
  void close_on_hide();

  /* ---- what a person has done, reported by the Shell ---- */

  void text_edited(const std::string &text, const std::string &key);
  void submitted();
  void keyboard_closed();
  /* row: its number, as text */
  void list_row_chosen(const std::string &row);

  /* Tells the page's scripts what was entered since the last call. The letters are on the screen
   * already, so a slow page does not hold up a fast finger. */
  void deliver_typed_keys();

private:
  void scroll_into_view(int node);

  const EngineHost &host_;
  Shell &shell_;
  View &view_;
  Page &page_;
  PageArea &page_area_;
  ScriptContext &script_;
  DocumentUpdater &document_;
};
