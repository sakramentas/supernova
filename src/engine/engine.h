/* SPDX-License-Identifier: MIT
 *
 * The page engine: all its parts, and what goes on between them. There is one engine, and
 * everything in it happens on one thread.
 *
 *   Shell             the toolbar, the keyboard, lists and video controls around the page
 *   View              lays the page out and paints it
 *   ScriptContext     the page's scripts; they reach the other parts through script/bindings.cpp
 *   Window            the picture of all that, for the host
 *
 *   DocumentUpdater   from the scripts' DOM to the View
 *   PagePresenter     from the View to the Window
 *   PageArea          the room that the Shell leaves for the View
 *   InputPanel        from the keyboard to the scripts
 *   TouchInput        from the finger to the scripts and the View
 *   VideoController   between the scripts, the host's player and the Shell
 *   Navigation        from page to page
 *
 * The functions of Engine itself are those of EngineApi (src/abi/engine_api.h).
 */
#pragma once

#include <string>

#include "abi/engine_api.h"
#include "engine/document_updater.h"
#include "engine/input_panel.h"
#include "engine/navigation.h"
#include "engine/page.h"
#include "engine/page_area.h"
#include "engine/page_presenter.h"
#include "engine/script/script_context.h"
#include "engine/site_app.h"
#include "engine/touch_input.h"
#include "engine/ui/shell.h"
#include "engine/video_controller.h"
#include "engine/view.h"
#include "engine/window.h"

struct Engine {
  explicit Engine(const EngineHost &engine_host) : host(engine_host) {}

  const EngineHost &host;

  /* The open page. Every new page replaces it as a whole. */
  Page page;

  Window window;
  Shell shell;
  View view;
  ScriptContext script{*this};

  PagePresenter presenter{host, window, shell, view, video};
  PageArea page_area{shell, view, presenter};
  DocumentUpdater document{host, view, page, presenter, script};
  InputPanel input_panel{host, shell, view, page, page_area, script, document};
  VideoController video{host, window, shell, view, presenter, page_area, script, input_panel};
  TouchInput touch_input{host, shell, view, page, presenter, script, document, video};
  Navigation navigation{host, shell, view, page};

  /* ---- for the host ---- */

  bool start(int width, int height, int banner, bool full_screen);
  void load(int serial, const char *url, const char *html, unsigned size, int kind);
  void resize(int width, int height, int banner, bool full_screen);
  int tick();
  void fetch_done(int id, int status, const char *headers, const void *body, unsigned size);
  void stats(unsigned out[8]) const;

private:
  void connect_shell();
  void become_site_app(const SiteApp &site_app);
  bool load_fonts();
  void on_shell_action(Shell::Action action, const std::string &text, const std::string &key);
  void go_back();
  void open_home();
  void open_typed_address(const std::string &text);
  bool open_fragment(const std::string &url);
  void restore_page_lines(int from, int to);

  bool paint_shell();
  void paint_video_controls();
  int run_timers(unsigned now);
};
