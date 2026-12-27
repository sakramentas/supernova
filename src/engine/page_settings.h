/* SPDX-License-Identifier: MIT
 *
 * What a person sets in the menu for the open page: the zoom, and whether its site is to send the
 * page for telephones or the one for computers. Both are kept for the site (SiteSettingsStore).
 */
#pragma once

#include <string>

#include "abi/engine_api.h"
#include "engine/document_updater.h"
#include "engine/navigation.h"
#include "engine/page.h"
#include "engine/script/script_context.h"
#include "engine/site_settings.h"
#include "engine/ui/shell.h"
#include "engine/view.h"

class PageSettings {
public:
  PageSettings(const EngineHost &host, Shell &shell, View &view, Page &page, ScriptContext &script,
               DocumentUpdater &document, Navigation &navigation, SiteSettingsStore &store)
      : host_(host), shell_(shell), view_(view), page_(page), script_(script), document_(document),
        navigation_(navigation), store_(store) {}

  /* A new page is about to begin. is_own_page: it only stands at the site's address, as an error
   * page does. */
  void page_replaced(bool is_own_page);

  /* The menu shows the new number at once. The page follows after a short pause, since laying it
   * out takes long and people press the button several times. */
  void set_zoom(int percent);

  /* Asks the site for its other page. */
  void set_desktop_site(bool is_wanted);

  /* To be called with every tick. Returns the milliseconds until the next call is due. */
  int tick(unsigned now);

private:
  void show_in_menu();
  float pixels_per_css_pixel() const;

  const EngineHost &host_;
  Shell &shell_;
  View &view_;
  Page &page_;
  ScriptContext &script_;
  DocumentUpdater &document_;
  Navigation &navigation_;
  SiteSettingsStore &store_;

  /* Whose settings these are. */
  std::string url_;
  SiteSettings settings_;

  bool is_zoom_pending_ = false;
  unsigned zoom_due_at_ = 0;
};
