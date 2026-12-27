// SPDX-License-Identifier: MIT
#include "engine/engine.h"

#include <algorithm>
#ifndef __arm__
#include <cstdlib>
#endif
#include <utility>

#include "engine/address.h"
#include "engine/gzip.h"
#include "engine/internal_pages.h"
#include "engine/log.h"
#include "engine/text.h"

#include <litehtml/render_item.h>

/* What tick() returns while there is no page, in milliseconds. */
static constexpr int WAIT_WITHOUT_PAGE = 100;

/* While a new layout has to wait, tick() comes back within these times. */
static constexpr int MIN_WAIT_FOR_LAYOUT = 5;
static constexpr int MAX_WAIT_FOR_LAYOUT = 30;

/* With more time than this until the next work, the page is painted ahead of the scrolling. */
static constexpr int MIN_TIME_TO_PAINT_AHEAD = 4;

/* ---- the start ---- */

bool Engine::start(int width, int height, int banner, bool full_screen) {
  connect_shell();
  shell.resize(width, height, banner, full_screen);
  window.resize(width, height);
  const SiteApp site_app = read_site_app(host);
  become_site_app(site_app);
  view.resize(width, shell.page_height());
  if (!load_fonts() || !script.start()) {
    return false;
  }

  navigation.open(navigation.home());
  if (!site_app.name.empty()) {
    show_splash(host, view, site_app.name);
    presenter.request_repaint();
  }
  return true;
}

/* Does nothing in the browser itself. */
void Engine::become_site_app(const SiteApp &site_app) {
  if (!site_app.home_url.empty()) {
    navigation.set_home(site_app.home_url);
  }
  if (!site_app.name.empty()) {
    shell.set_site_app(site_app.name, site_app.home_url);
    shell.set_toolbar_hidden(site_app.hides_toolbar);
  }
}

bool Engine::load_fonts() {
  /* In the order that font_load() wants. Only the first one is indispensable. */
  static const char *const FILES[] = {"font-regular.ttf", "font-semibold.ttf", "font-signs.ttf"};
  int face = 0;
  for (const char *name : FILES) {
    unsigned size = 0;
    const void *file = host.read_file(name, &size); // never released: letters are drawn from it
    if (!font_load(face, file, size)) {
      log_line(host, "[engine] no %s", name);
      if (face == 0) {
        return false;
      }
    }
    face++;
  }
  return true;
}

/* ---- pages ---- */

void Engine::load(int serial, const char *url, const char *html, unsigned size, int kind) {
  if (!navigation.is_awaited(serial)) {
    return;
  }
  if (kind == LOAD_MEDIA) {
    navigation.open_media_page(url);
    return;
  }

  const bool is_error_page = kind == LOAD_ERROR_PAGE;
  const Navigation::Arrival arrival = navigation.arrive(url, is_error_page);
  script.end_page();
  view.clear_canvases();
  if (navigation.is_waiting_for_page()) {
    navigation.stop(); // the old page's farewell has asked for another one: too late
  }
  video.close();

  Page next;
  next.generation = page.generation + 1;
  next.url = arrival.url;
  next.is_error_page = is_error_page;
  next.scroll_top_to_restore = arrival.scroll_top_to_restore;
  page = std::move(next);

  navigation.update_toolbar();
  input_panel.close();
  page_search.close();
  touch_input.page_replaced();
  view.scroll_to(0);
  scroll_notice.page_replaced();
  page_settings.page_replaced(is_error_page || arrival.is_stand_in);

  view.styles().forget_page();
  if (script.start_page()) {
    JSContext *context = script.context();
    script.call("startPage",
                {JS_NewString(context, page.url.c_str()), JS_NewStringLen(context, html, size),
                 JS_NewBool(context, arrival.is_stand_in)});
  }
}

void Engine::fetch_done(int id, int status, const char *headers, const void *body, unsigned size) {
  if (!script.is_running() || !page.owns_request(id)) {
    return;
  }
  page.requests_answered++;
  JSContext *context = script.context();
  script.call("fetchDone",
              {JS_NewInt32(context, Page::script_request_id(id)), JS_NewInt32(context, status),
               JS_NewString(context, headers ? headers : ""),
               JS_NewArrayBufferCopy(context, (const uint8_t *)body, size)});
}

/* ---- the window ---- */

void Engine::resize(int width, int height, int banner, bool full_screen) {
  shell.resize(width, height, banner, full_screen);
  window.resize(width, height);
  window.mark_changed(0, height);

  const bool page_has_new_size = page_area.resize(width);
  presenter.request_full_repaint();
  if (page_has_new_size && script.is_running()) {
    script.call("resized");
  }
}

bool Engine::paint_shell() {
  int from;
  int to;
  if (!shell.paint(window.pixels(), window.width(), &from, &to)) {
    return false;
  }
  window.mark_changed(from, to);
  return true;
}

void Engine::paint_video_controls() {
  int from;
  int to;
  if (shell.paint_video_controls(window.pixels(), window.width(), &from, &to)) {
    window.mark_changed(from, to);
  }
}

/* Something that lay on the page is gone, or has moved. What was behind it comes back. */
void Engine::restore_page_lines(int from, int to) {
  if (video.is_full_screen()) {
    video.paint_full_screen(from, to);
  } else {
    presenter.restore_lines(from, to);
  }
}

/* ---- the regular work ---- */

int Engine::tick() {
  const unsigned now = host.ticks();
  int wait = shell.tick(now);
  if (paint_shell()) {
    return 0; // the host fetches this before anything else: the finger is waiting for it
  }
  if (!script.is_running()) { // no page yet; at most a site app's splash
    if (presenter.has_work()) {
      presenter.paint();
    }
    return WAIT_WITHOUT_PAGE;
  }

  script.reset_time_spent();
  if (!page.typed_keys.empty()) {
    input_panel.deliver_typed_keys();
    if (paint_shell()) {
      return 0;
    }
  }
  if (document.is_waiting_for_first_layout()) {
    document.update();
    if (!document.is_waiting_for_first_layout()) {
      presenter.paint();
      return 0; // the page is to be seen before its timers run, which may take long
    }
  }
  wait = std::min(wait, page_settings.tick(now));
  wait = std::min(wait, scroll_notice.tick(now));
  wait = std::min(wait, run_timers(now));
  stop_page_that_never_ends();
  if (script.is_out_of_memory()) {
    give_up_page();
    return 0;
  }
  wait = std::min(wait, video.update(now));
  if (!document.update_if_due()) {
    wait = std::min(std::max(wait, MIN_WAIT_FOR_LAYOUT), MAX_WAIT_FOR_LAYOUT);
  }
  page_search.tick();
  navigation.update_progress();
  wait = std::min(wait, touch_input.glide(now));

  video.update_controls(host.ticks());
  const bool is_idle = wait > MIN_TIME_TO_PAINT_AHEAD && !touch_input.is_down() &&
                       !window.has_changes() && !video.is_full_screen();
  if (presenter.has_work()) {
    presenter.paint();
  } else if (is_idle && view.paint_ahead()) {
    wait = 1;
  }
  paint_video_controls();
  paint_shell();
  return window.has_changes() ? 0 : wait;
}

/* Its scripts would keep the engine from everything else, again and again. */
void Engine::stop_page_that_never_ends() {
  if ((script.never_ends() || page.layout_is_hopeless) && !script.page_scripts_are_stopped()) {
    script.stop_page_scripts();
    document.update_without_delay();
  }
}

/* The page is thrown away, and with it the memory that it holds. */
void Engine::give_up_page() {
  static const char NOTICE[] =
      "<body style='margin:0;padding:40px;background:#0a0a0e;color:#fff4e6;font-size:24px;"
      "line-height:1.5'><h1 style='font-size:32px'>This page is too large for the car</h1>"
      "<p>It has arrived, but it needs more memory than Supernova may take, so it was closed.</p>"
      "<p>Everything else goes on working: go back, or open another page. The site may have a "
      "smaller page for the same thing, for example its search or a single article.</p>";

  log_line(host, "[engine] this page needs too much memory: it is given up");
  video.close();
  input_panel.close();
  page_search.close();
  script.abandon_page();
  view.styles().forget_page();
  view.set_html(NOTICE, sizeof NOTICE - 1);
  view.layout();
  view.scroll_to(0);
  page.requests_answered = page.requests_sent; // the others have nobody to go to any more
  navigation.update_progress();
  presenter.request_full_repaint();
}

/* Returns the milliseconds until the next timer is due. */
int Engine::run_timers(unsigned now) {
  return script.call("runTimers", {JS_NewFloat64(script.context(), now)}).to_int();
}

void Engine::stats(unsigned out[8]) const {
#ifndef __arm__
  if (getenv("TRACE_RENDER")) {
    log_line(host, "[render] snapshots=%u words=%u layouts=%u bands=%u moves=%u", page.snapshots,
             page.word_commits, page.layouts, view.bands_drawn, page.moves);
  }
#endif
  out[0] = script.time_spent_ms();
  out[1] = document.last_parse_ms();
  out[2] = document.last_layout_ms();
  out[3] = presenter.last_paint_ms();
  out[4] = view.node_count;
  out[5] = (unsigned)script.memory_used();
  out[6] = (unsigned)view.document_height();
  out[7] = (unsigned)view.scroll_top;
}

/* ---- the buttons of the Shell ---- */

void Engine::connect_shell() {
  shell.on_action = [this](Shell::Action action, const std::string &text, const std::string &key) {
    on_shell_action(action, text, key);
  };
  shell.video_controls().on_command = [this](const char *command, float value) {
    if (script.is_running()) {
      JSContext *context = script.context();
      script.call("videoControl", {JS_NewString(context, command), JS_NewFloat64(context, value)});
    }
  };
  shell.restore_page_lines = [this](int from, int to) { restore_page_lines(from, to); };
}

void Engine::on_shell_action(Shell::Action action, const std::string &text,
                             const std::string &key) {
  switch (action) {
  case Shell::Action::Back:
    go_back();
    break;
  case Shell::Action::Home:
    open_home();
    break;
  case Shell::Action::Navigate:
    page_area.update(); // the keyboard has been closed
    open_typed_address(text);
    break;
  case Shell::Action::Reload:
    navigation.reload();
    break;
  case Shell::Action::Stop:
    navigation.stop();
    document.update_without_delay();
    break;
  case Shell::Action::SaveSite:
    if (script.is_running()) {
      script.call("starPressed");
    }
    break;

  case Shell::Action::FullScreen:
    host.request_full_screen();
    break;
  case Shell::Action::PageAreaChanged:
    page_area.update();
    break;
  case Shell::Action::SetZoom:
    page_settings.set_zoom(std::stoi(text));
    break;
  case Shell::Action::SetDesktopSite:
    page_settings.set_desktop_site(text == "desktop");
    break;
  case Shell::Action::Find:
    page_search.set_words(text);
    break;
  case Shell::Action::FindNext:
    page_search.go_on(std::stoi(text));
    break;
  case Shell::Action::ToolbarHidden:
    save_toolbar_choice(host, text);
    if (script.is_running()) {
      script.call("resized");
    }
    break;

  case Shell::Action::KeyboardOpened:
    if (shell.has_banner()) {
      host.request_full_screen(); // the open tile is too small for the keyboard
    }
    page_area.update();
    break;
  case Shell::Action::TextEdited:
    input_panel.text_edited(text, key);
    break;
  case Shell::Action::Submit:
    input_panel.submitted();
    break;
  case Shell::Action::KeyboardClosed:
    input_panel.keyboard_closed();
    break;
  case Shell::Action::ListItemChosen:
    input_panel.list_row_chosen(text);
    break;
  }
}

void Engine::go_back() {
  if (navigation.is_waiting_for_page()) {
    navigation.stop(); // the next page has not come yet: we are still where back leads to
    return;
  }
  /* First through the history that the page has made itself. */
  const bool page_went_back = script.is_running() && script.call("historyBack").to_bool();
  if (!page_went_back) {
    navigation.go_back(1);
  }
}

void Engine::open_home() {
  if (page.url == navigation.home() && !page.is_error_page) {
    return;
  }
  /* The home page has several tabs. From another one it is only a step inside the page. */
  const bool is_own_home_page = navigation.home() == HOME_PAGE;
  if (!is_own_home_page || !open_fragment(home_tab_url(HomeTab::Home))) {
    navigation.open_home();
  }
}

void Engine::open_typed_address(const std::string &text) {
  const std::string url = url_from_typed_text(text);
  if (!url.empty() && !open_fragment(url)) {
    navigation.open(url);
  }
}

/* A place inside the page that is open needs no new page. Returns false if the address is that of
 * another page. */
bool Engine::open_fragment(const std::string &url) {
  if (!script.is_running() || page.url.empty() || page.is_error_page) {
    return false;
  }
  JSContext *context = script.context();
  const bool was_opened =
      script.call("openFragment", {JS_NewStringLen(context, url.data(), url.size())}).to_bool();
  if (was_opened && navigation.is_waiting_for_page()) {
    navigation.stop(); // a person has decided to stay on this page
  }
  return was_opened;
}

/* ---- the interface to the host ---- */

/* Made by engine_init(). It lives as long as the program. */
static Engine *engine;

/* For calls that can lead to scripts. */
static Engine &engine_for_scripts() {
  engine->script.start_time_limit();
  return *engine;
}

static const EngineApi API = {
    /* start */
    [](int width, int height, int banner, int full_screen) -> int {
      return engine->start(width, height, banner, full_screen);
    },
    /* load */
    [](int serial, const char *url, const char *html, unsigned size, int kind) {
      engine_for_scripts().load(serial, url, html, size, kind);
    },
    /* resize */
    [](int width, int height, int banner, int full_screen) {
      engine_for_scripts().resize(width, height, banner, full_screen);
    },
    /* hide */
    [] {
      engine->touch_input.stop_glide();
      engine_for_scripts().input_panel.close_on_hide();
    },
    /* touch */
    [](int kind, int x, int y) { engine_for_scripts().touch_input.touch(kind, x, y); },
    /* tick */
    []() -> int { return engine_for_scripts().tick(); },
    /* draw */
    [](unsigned short *pixels, unsigned stride, int *from, int *to) -> int {
      return engine->window.copy_changes(pixels, stride, from, to);
    },
    /* fetch_done */
    [](int id, int status, const char *headers, const void *body, unsigned size) {
      engine_for_scripts().fetch_done(id, status, headers, body, size);
    },
    /* gunzip */
    [](const void *data, unsigned size, unsigned *unpacked_size) {
      return gunzip(engine->host, data, size, unpacked_size);
    },
    /* stats */
    [](unsigned out[8]) { engine->stats(out); },
    /* video_rect */
    [](int rect[4]) -> int { return engine->video.picture_rect(rect); },
};

const EngineApi *engine_init(const EngineHost *host) {
  engine = new Engine(*host);
  litehtml::layout_must_stop = [] { return engine->work_limit.is_over(); };
  return &API;
}

#ifndef __arm__
/* For the desktop program's "type:" step: the middle of the key that writes or does this. Returns 0
 * if it is not on the keyboard that is shown. */
int engine_key(const char *key, int *x, int *y) {
  return engine->shell.find_key(key, x, y);
}
#endif
