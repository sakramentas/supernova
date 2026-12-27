// SPDX-License-Identifier: MIT
//
// Every function here reads its arguments, passes them to the part of the engine that does the
// work, and turns the answer into a JavaScript value. The table at the end says what each one is
// for.
#include "engine/script/bindings.h"

#include <initializer_list>
#include <string>
#include <vector>

#include "abi/engine_api.h"
#include "abi/user_agent.h"
#include "engine/css_compat.h"
#include "engine/engine.h"
#include "engine/log.h"
#include "engine/script/js_values.h"
#include "engine/script/modules.h"
#include "engine/script/script_context.h"
#include "engine/site_app_icons.h"
#include "engine/text.h"

namespace {

/* The head of a function for the table. arguments[] is never shorter than the table says: QuickJS
 * fills it up with undefined. */
#define NATIVE_FUNCTION(name)                                                                      \
  JSValue name([[maybe_unused]] JSContext *context, JSValueConst, int,                             \
               [[maybe_unused]] JSValueConst *arguments)

/* ---- arguments and results ---- */

int to_int(JSContext *context, JSValueConst value) {
  int32_t number = 0;
  JS_ToInt32(context, &number, value);
  return number;
}

/* The contents of an ArrayBuffer, which still belong to it. nullptr for everything else. */
struct Bytes {
  uint8_t *data = nullptr;
  size_t size = 0;

  Bytes(JSContext *context, JSValueConst value) {
    if (JS_IsObject(value)) {
      data = JS_GetArrayBuffer(context, &size, value);
    }
  }
};

JSValue new_string(JSContext *context, const std::string &text) {
  return JS_NewStringLen(context, text.data(), text.size());
}

JSValue new_number_array(JSContext *context, std::initializer_list<float> numbers) {
  JSValue array = JS_NewArray(context);
  uint32_t index = 0;
  for (float number : numbers) {
    JS_SetPropertyUint32(context, array, index++, JS_NewFloat64(context, number));
  }
  return array;
}

/* A text that the host has allocated, or "" for nullptr. Releases it. */
JSValue take_host_string(JSContext *context, char *text) {
  if (!text) {
    return JS_NewString(context, "");
  }
  JSValue string = JS_NewString(context, text);
  engine_of(context).host.release(text);
  return string;
}

/* ---- the document and its picture ---- */

NATIVE_FUNCTION(move_boxes) {
  Engine &engine = engine_of(context);
  int64_t count = 0;
  if (engine.page.has_new_html || JS_GetLength(context, arguments[0], &count) < 0 || count < 5 ||
      count > 640 || count % 5) {
    return JS_FALSE;
  }
  std::vector<View::Movement> moves;
  for (uint32_t i = 0; i < count; i += 5) {
    const JsValue id(context, JS_GetPropertyUint32(context, arguments[0], i));
    float px[4];
    for (uint32_t j = 0; j < 4; j++) {
      const JsValue value(context, JS_GetPropertyUint32(context, arguments[0], i + 1 + j));
      double number;
      if (JS_ToFloat64(context, &number, value.get()) || !std::isfinite(number) ||
          fabs(number) > 65536) {
        return JS_FALSE;
      }
      px[j] = (float)number;
    }
    moves.push_back({id.to_int(), px[0], px[1], px[2], px[3]});
  }
  if (!engine.view.move_boxes(moves)) {
    return JS_FALSE;
  }
  engine.page.needs_reflow = true;
  ++engine.page.moves;
  return JS_TRUE;
}

NATIVE_FUNCTION(patch_words) {
  Engine &engine = engine_of(context);
  int64_t count = 0;
  if (engine.page.has_new_html || JS_GetLength(context, arguments[0], &count) < 0 || count < 2 ||
      count > 256 || (count % 2)) {
    return JS_FALSE;
  }
  std::vector<std::pair<int, std::string>> words;
  for (uint32_t i = 0; i < count; i += 2) {
    const JsValue id(context, JS_GetPropertyUint32(context, arguments[0], i));
    const JsValue value(context, JS_GetPropertyUint32(context, arguments[0], i + 1));
    const JsString word(context, value.get());
    words.emplace_back(id.to_int(), std::string(word.c_str(), word.size()));
  }
  const auto change = engine.view.replace_words(words);
  if (change == View::Change::Snapshot) {
    return JS_FALSE;
  }
  engine.page.needs_reflow |= change == View::Change::Layout;
  engine.presenter.request_repaint();
  ++engine.page.word_commits;
  return JS_TRUE;
}

NATIVE_FUNCTION(set_document) {
  const JsString html(context, arguments[0]);
  engine_of(context).document.set_html(html.c_str(), html.size());
  return JS_UNDEFINED;
}

NATIVE_FUNCTION(add_style_sheet) {
  const JsString css(context, arguments[0]);
  Engine &engine = engine_of(context);
  const int number = engine.view.styles().add_sheet(modern(css.c_str(), css.size()));
  if (!number) {
    log_line(engine.host, "[page] too much CSS: a sheet of %u KB is left out",
             (unsigned)(css.size() / 1024));
  }
  return JS_NewInt32(context, number);
}

NATIVE_FUNCTION(drop_style_sheet) {
  engine_of(context).view.styles().drop_sheet(to_int(context, arguments[0]));
  return JS_UNDEFINED;
}

NATIVE_FUNCTION(show_style_sheets) {
  std::vector<PageStyles::ShownSheet> sheets;
  int64_t count = 0;
  JS_GetLength(context, arguments[0], &count);
  for (uint32_t i = 0; i < count; i++) {
    const JsValue number(context, JS_GetPropertyUint32(context, arguments[0], i));
    const JsValue media(context, JS_GetPropertyUint32(context, arguments[1], i));
    const JsString query(context, media.get());
    sheets.push_back({number.to_int(), std::string(query.c_str(), query.size())});
  }
  engine_of(context).view.styles().show_sheets(std::move(sheets));
  return JS_UNDEFINED;
}

NATIVE_FUNCTION(lower_css) {
  const JsString css(context, arguments[0]);
  return new_string(context, modern(css.c_str(), css.size()));
}

NATIVE_FUNCTION(image_info) {
  const JsString url(context, arguments[0]);
  const Image *image = engine_of(context).view.completed_image(url.c_str());
  return image ? new_number_array(context, {(float)image->width, (float)image->height}) : JS_NULL;
}

NATIVE_FUNCTION(set_image) {
  const JsString url(context, arguments[0]);
  const Bytes image(context, arguments[1]);
  engine_of(context).document.set_image(url.c_str(), image.data, image.size);
  return JS_UNDEFINED;
}

NATIVE_FUNCTION(element_box) {
  Engine &engine = engine_of(context);
  engine.document.update();
  float box[4];
  if (!engine.view.node_box(to_int(context, arguments[0]), box)) {
    return JS_NULL;
  }
  const float zoom = engine.view.zoom();
  return new_number_array(context, {box[0] / zoom, box[1] / zoom, box[2] / zoom, box[3] / zoom});
}

NATIVE_FUNCTION(viewport) {
  const View &view = engine_of(context).view;
  const float zoom = view.zoom();
  return new_number_array(context, {(float)view.width / zoom, (float)view.height / zoom,
                                    view.scroll_top / zoom, view.document_height() / zoom});
}

NATIVE_FUNCTION(scroll_to) {
  Engine &engine = engine_of(context);
  double y = 0;
  JS_ToFloat64(context, &y, arguments[0]);
  engine.document.update();
  engine.view.scroll_to((float)y * engine.view.zoom());
  engine.presenter.request_repaint();
  return JS_UNDEFINED;
}

/* ---- pages and the network ---- */

NATIVE_FUNCTION(user_agent) {
  const bool is_desktop_site = engine_of(context).page.is_desktop_site;
  return JS_NewString(context, is_desktop_site ? USER_AGENT_DESKTOP : USER_AGENT_MOBILE);
}

NATIVE_FUNCTION(navigate) {
  Navigation &navigation = engine_of(context).navigation;
  const JsString url(context, arguments[0]);
  const bool in_place = to_int(context, arguments[1]) != 0;
  if (JS_IsString(arguments[2])) {
    const JsString post_body(context, arguments[2]);
    navigation.open(url.c_str(), post_body.c_str());
  } else if (in_place) {
    navigation.open_in_place(url.c_str());
  } else {
    navigation.open(url.c_str());
  }
  return JS_UNDEFINED;
}

NATIVE_FUNCTION(go_back) {
  const int pages = to_int(context, arguments[0]);
  return JS_NewBool(context, engine_of(context).navigation.go_back(pages));
}

NATIVE_FUNCTION(set_address) {
  Engine &engine = engine_of(context);
  engine.page.url = JsString(context, arguments[0]).c_str();
  engine.page.title = JsString(context, arguments[1]).c_str();
  engine.page.is_saved = JS_ToBool(context, arguments[2]);
  engine.page.has_own_history = JS_ToBool(context, arguments[3]);
  engine.navigation.update_toolbar();
  return JS_UNDEFINED;
}

NATIVE_FUNCTION(fetch) {
  Engine &engine = engine_of(context);
  const int id = engine.page.host_request_id(to_int(context, arguments[0]));
  const JsString method(context, arguments[1]);
  const JsString url(context, arguments[2]);
  const JsString headers(context, arguments[3]);
  const Bytes body(context, arguments[4]);
  const int options = (to_int(context, arguments[5]) ? REQUEST_ALLOW_CACHED : 0) |
                      (engine.page.is_desktop_site ? REQUEST_DESKTOP_SITE : 0);
  if (!engine.page.is_loaded) {
    engine.page.requests_sent++;
  }
  engine.host.fetch(id, method.c_str(), url.c_str(), headers.c_str(), body.data,
                    (unsigned)body.size, options);
  return JS_UNDEFINED;
}

NATIVE_FUNCTION(cookies) {
  const EngineHost &host = engine_of(context).host;
  if (!JS_IsString(arguments[0])) {
    host.cookies(nullptr, nullptr); // delete all
    return JS_UNDEFINED;
  }
  const JsString url(context, arguments[0]);
  if (!JS_IsString(arguments[1])) {
    return take_host_string(context, host.cookies(url.c_str(), nullptr));
  }
  const JsString new_cookie(context, arguments[1]);
  host.cookies(url.c_str(), new_cookie.c_str());
  return JS_UNDEFINED;
}

/* ---- files ---- */

NATIVE_FUNCTION(read_file) {
  const EngineHost &host = engine_of(context).host;
  const JsString name(context, arguments[0]);
  unsigned size = 0;
  void *file = host.read_file(name.c_str(), &size);
  if (!file) {
    return JS_NULL;
  }
  JSValue buffer = JS_NewArrayBufferCopy(context, (const uint8_t *)file, size);
  host.release(file);
  return buffer;
}

NATIVE_FUNCTION(write_file) {
  const JsString name(context, arguments[0]);
  const JsString text(context, arguments[1]);
  const int written =
      engine_of(context).host.write_file(name.c_str(), text.c_str(), (unsigned)text.size());
  return JS_NewBool(context, written);
}

/* ---- input ---- */

NATIVE_FUNCTION(show_keyboard) {
  InputPanel &input_panel = engine_of(context).input_panel;
  const int kind = to_int(context, arguments[0]);
  if (kind < 0) {
    input_panel.close_for_page();
    return JS_UNDEFINED;
  }
  const JsString value(context, arguments[1]);
  const JsString hint(context, arguments[2]);
  const int node = to_int(context, arguments[3]);
  input_panel.open_keyboard((InputKind)kind, value.c_str(), hint.c_str(), node);
  return JS_UNDEFINED;
}

NATIVE_FUNCTION(show_list) {
  std::vector<std::string> labels;
  const int count = JsValue(context, JS_GetPropertyStr(context, arguments[0], "length")).to_int();
  for (int i = 0; i < count; i++) {
    const JsValue label(context, JS_GetPropertyUint32(context, arguments[0], (uint32_t)i));
    labels.push_back(JsString(context, label.get()).c_str());
  }
  const int chosen = to_int(context, arguments[1]);
  const int node = to_int(context, arguments[2]);
  engine_of(context).input_panel.open_list(labels, chosen, node);
  return JS_UNDEFINED;
}

/* ---- video ---- */

/* Beyond the commands of EngineHost.video_command. Only the runtime and this file know them. */
enum { VIDEO_OPEN = 0, VIDEO_FULL_SCREEN = 50 };

NATIVE_FUNCTION(media) {
  VideoController &video = engine_of(context).video;
  const int command = to_int(context, arguments[0]);
  const int value = to_int(context, arguments[1]);
  if (command == VIDEO_OPEN) {
    const JsString url(context, arguments[2]);
    const JsString headers(context, arguments[3]);
    video.open(url.c_str(), headers.c_str(), to_int(context, arguments[4]));
  } else if (command == VIDEO_FULL_SCREEN) {
    video.set_full_screen(value != 0);
  } else {
    video.command(command, value);
  }
  return JS_UNDEFINED;
}

/* ---- site apps ---- */

/* Beyond the commands of EngineHost.site_app_command. */
enum { SITE_APP_PREVIEW = 0 };

NATIVE_FUNCTION(site_app) {
  Engine &engine = engine_of(context);
  const int command = to_int(context, arguments[0]);
  const unsigned id = (unsigned)to_int(context, arguments[1]);
  const JsString name(context, arguments[2]);
  const JsString url(context, arguments[3]);
  const Bytes image(context, arguments[4]);
  const JsString letter(context, arguments[5]);
  const uint32_t color = (uint32_t)to_int(context, arguments[6]);
  const SiteAppIconSource icon_source = {image.data, (unsigned)image.size, letter.c_str(), color};

  if (command == SITE_APP_PREVIEW) {
    const SiteAppIcons icons = draw_site_app_icons(icon_source, true);
    const std::string &png = icons.png[SITE_APP_PREVIEW_ICON];
    engine.view.set_image(name.c_str(), png.data(), (unsigned)png.size());
    return JS_NewInt32(context, icons.image_side);
  }

  SiteAppIcons icons;
  const bool has_new_icon = image.size > 0 || letter.size() > 0;
  if (command == SITE_APP_INSTALL || (command == SITE_APP_UPDATE && has_new_icon)) {
    icons = draw_site_app_icons(icon_source, false);
  }
  const void *files[SITE_APP_ICONS];
  unsigned sizes[SITE_APP_ICONS];
  for (int i = 0; i < SITE_APP_ICONS; i++) {
    files[i] = icons.png[i].data();
    sizes[i] = (unsigned)icons.png[i].size();
  }
  const int accepted =
      engine.host.site_app_command(command, id, name.c_str(), url.c_str(), files, sizes);
  return JS_NewInt32(context, accepted);
}

NATIVE_FUNCTION(site_apps) {
  return take_host_string(context, engine_of(context).host.site_apps_json());
}

/* ---- scripts ---- */

NATIVE_FUNCTION(measure_text) {
  const JsString text(context, arguments[0]);
  Font font = {};
  font.face = to_int(context, arguments[2]) ? FONT_SEMIBOLD : FONT_REGULAR;
  font.size = (float)to_int(context, arguments[1]);
  if (!(font.size > 0 && font.size <= 256) || text.size() > 4096) {
    return JS_NULL;
  }
  font_measure(font);
  return new_number_array(context, {text_width(font, text.c_str()), font.ascent, font.descent});
}

NATIVE_FUNCTION(canvas) {
  const int id = to_int(context, arguments[0]);
  const JsString op(context, arguments[1]);
  const JsString color(context, arguments[3]);
  int64_t count = 0;
  const JsString source(context, arguments[7]);
  float values[8] = {};
  if (id < 1 || JS_GetLength(context, arguments[2], &count) < 0 || count < 0 || count > 8) {
    return JS_FALSE;
  }
  for (int i = 0; i < count; ++i) {
    const JsValue value(context, JS_GetPropertyUint32(context, arguments[2], i));
    double number;
    if (JS_ToFloat64(context, &number, value.get()) || !std::isfinite(number) ||
        fabs(number) > 16384) {
      return JS_FALSE;
    }
    values[i] = (float)number;
  }
  double opacity, width;
  if (JS_ToFloat64(context, &opacity, arguments[5]) ||
      JS_ToFloat64(context, &width, arguments[6]) ||
      !(opacity >= 0 && opacity <= 1 && width > 0 && width <= 1024)) {
    return JS_FALSE;
  }
  const Bytes bytes(context, arguments[4]);
  auto &engine = engine_of(context);
  const auto result = engine.view.canvas(id, op.c_str(), values, color.c_str(), (float)opacity,
                                         (float)width, bytes.data, bytes.size, source.c_str());
  if (result == CanvasResult::Changed) {
    engine.presenter.request_repaint();
  }
  return JS_NewBool(context, result != CanvasResult::Error);
}

NATIVE_FUNCTION(worker_turn) {
  auto &engine = engine_of(context);
  const int id = to_int(context, arguments[0]);
  if (id <= 0) {
    return JS_NULL;
  }
  const bool start = JS_IsString(arguments[2]);
  for (ScriptWorker &worker : engine.script.workers) {
    if (worker.id != (start ? 0 : id)) {
      continue;
    }
    if (JS_IsNull(arguments[1])) {
      worker.close();
      return JS_UNDEFINED;
    }
    if (start) {
      if (!JS_IsString(arguments[1])) {
        return JS_NULL;
      }
      const JsString init(context, arguments[2]);
      return worker.step(context, engine, id, arguments[1], init.c_str(), init.size());
    }
    return worker.step(context, engine, id, arguments[1], nullptr, 0);
  }
  return JS_NULL;
}

NATIVE_FUNCTION(eval_script) {
  const JsString source(context, arguments[0]);
  const JsString name(context, arguments[1]);
  const bool is_module = to_int(context, arguments[2]) != 0;
  const JsValue result(context, JS_Eval(context, source.c_str(), source.size(), name.c_str(),
                                        is_module ? JS_EVAL_TYPE_MODULE : JS_EVAL_TYPE_GLOBAL));
  const bool failed = engine_of(context).script.report_exception(result.get(), name.c_str());
  return JS_NewBool(context, !failed);
}

NATIVE_FUNCTION(finish_import) {
  const JsString base(context, arguments[0]);
  const JsString name(context, arguments[1]);
  finish_dynamic_import(context, base.c_str(), name.c_str(), arguments[2]);
  return JS_UNDEFINED;
}

NATIVE_FUNCTION(first_error) {
  return new_string(context, engine_of(context).page.first_error);
}

/* ---- small things that the runtime needs ---- */

NATIVE_FUNCTION(log) {
  const JsString text(context, arguments[0]);
  log_line(engine_of(context).host, "%s", text.c_str());
  return JS_UNDEFINED;
}

NATIVE_FUNCTION(now) {
  return JS_NewFloat64(context, engine_of(context).host.ticks());
}

NATIVE_FUNCTION(decode_utf8) {
  const Bytes bytes(context, arguments[0]);
  return JS_NewStringLen(context, bytes.data ? (const char *)bytes.data : "", bytes.size);
}

NATIVE_FUNCTION(encode_utf8) {
  const JsString text(context, arguments[0]);
  return JS_NewArrayBufferCopy(context, (const uint8_t *)text.c_str(), text.size());
}

NATIVE_FUNCTION(fill_random) {
  const Bytes bytes(context, arguments[0]);
  if (bytes.data) {
    engine_of(context).host.random(bytes.data, (unsigned)bytes.size);
  }
  return JS_UNDEFINED;
}

/* ---- the table ---- */

struct NativeFunction {
  const char *name;
  JSCFunction *function;
  int argument_count;
};

const NativeFunction NATIVE_FUNCTIONS[] = {
    /* ---- the document and its picture ---- */

    /* setDocument(html): the whole document as it is now; the answer to the hook renderDocument */
    {"setDocument", set_document, 1},
    {"patchWords", patch_words, 1},
    {"moveBoxes", move_boxes, 1},
    /* addStyleSheet(css) → number: keeps a style sheet outside of the scripts' memory */
    {"addStyleSheet", add_style_sheet, 1},
    /* dropStyleSheet(number): it is not needed any more */
    {"dropStyleSheet", drop_style_sheet, 1},
    /* showStyleSheets(numbers, media queries): the sheets that count until the next call */
    {"showStyleSheets", show_style_sheets, 2},
    /* lowerCss(css) → css: rewrites modern CSS into what the layout library understands */
    {"lowerCss", lower_css, 1},
    /* setImage(url, bytes): the answer to the hook imageWanted; no bytes: there is no such image */
    {"imageInfo", image_info, 1},
    {"canvas", canvas, 8},
    {"measureText", measure_text, 3},
    {"setImage", set_image, 2},
    /* elementBox(node) → [x, y, width, height] in the viewport, or null if it is not shown. Lays
     * the page out first if it has changed */
    {"elementBox", element_box, 1},
    /* viewport() → [width, height, scrollTop, height of the document] */
    {"viewport", viewport, 0},
    /* scrollTo(top) */
    {"scrollTo", scroll_to, 1},

    /* ---- pages and the network ---- */

    /* userAgent(): how the browser introduces itself to the site of this page */
    {"userAgent", user_agent, 0},
    /* navigate(url, inPlace, postBody): opens another page. inPlace: the present one is not kept in
     * the history. postBody: the data of a submitted form, if there is one */
    {"navigate", navigate, 3},
    /* goBack(pages) → false if there are not so many */
    {"goBack", go_back, 1},
    /* setAddress(url, title, isSaved, hasOwnHistory): what the toolbar shows of this page */
    {"setAddress", set_address, 4},
    /* fetch(id, method, url, headers, body, allowCached): the hook fetchDone brings the answer with
     * the same id. headers: lines that end with \r\n; body: an ArrayBuffer or null */
    {"fetch", fetch, 6},
    /* cookies(url) → the cookies that this address may see, as in document.cookie
     * cookies(url, cookie): stores one
     * cookies(): deletes all */
    {"cookies", cookies, 2},

    /* ---- files of the app or of its data folder ---- */

    /* readFile(name) → ArrayBuffer, or null if there is no such file */
    {"readFile", read_file, 1},
    /* writeFile(name, text) → false if it did not work */
    {"writeFile", write_file, 2},

    /* ---- input ---- */

    /* showKeyboard(kind, value, hint, node): for the field with this number. kind is one of
     * InputKind; below 0 the keyboard goes away. The hook textTyped brings the text */
    {"showKeyboard", show_keyboard, 4},
    /* showList(labels, chosen, node): a list to choose from, for a <select>. The hook textTyped
     * brings the number of the row */
    {"showList", show_list, 3},

    /* ---- video ---- */

    /* media(VIDEO_OPEN, 0, url, headers, node): plays this in the element with this number
     * media(VIDEO_FULL_SCREEN, 0 or 1)
     * media(command, value): MEDIA_PLAY... of media_api.h or VIDEO_SET_VOLUME... of engine_api.h
     * The hook videoStateChanged tells what comes of it */
    {"media", media, 5},

    /* ---- site apps ---- */

    /* siteApp(command, id, name, url, image, letter, color)
     * SITE_APP_PREVIEW: draws the icon of a new one; <img src=name> shows it then. → the longer
     *   side of the given image, 0 if it cannot be read
     * SITE_APP_INSTALL, SITE_APP_REMOVE, SITE_APP_UPDATE → 0 if the host is still busy */
    {"siteApp", site_app, 7},
    /* siteApps() → JSON, see EngineHost.site_apps_json */
    {"siteApps", site_apps, 0},

    /* ---- scripts ---- */

    /* evalScript(source, name, isModule) → false if it threw. The page's scripts run through this
     * one by one, so that an error in one does not end the others */
    {"evalScript", eval_script, 3},
    /* workerTurn(id, source or message or null to close, optional bootstrap) → messages or null on
     * failure
     */
    {"workerTurn", worker_turn, 3},
    {"copyMessage", copy_worker_message, 2},
    /* finishImport(base, name, token): the answer to the hook importModule, as soon as the module
     * can be loaded */
    {"finishImport", finish_import, 3},
    /* firstError() → the first error in a script of this page, or "" */
    {"firstError", first_error, 0},

    /* ---- small things that the runtime needs ---- */

    /* log(text) */
    {"log", log, 1},
    /* now() → milliseconds with an arbitrary start */
    {"now", now, 0},
    /* decodeUtf8(buffer) → string, "" for null */
    {"decodeUtf8", decode_utf8, 1},
    /* encodeUtf8(string) → ArrayBuffer */
    {"encodeUtf8", encode_utf8, 1},
    /* fillRandom(buffer): overwrites it with random bytes from the host */
    {"fillRandom", fill_random, 1},
};

} // namespace

JSValue make_native_object(JSContext *context) {
  JSValue native = JS_NewObject(context);
  for (const NativeFunction &entry : NATIVE_FUNCTIONS) {
    JS_SetPropertyStr(context, native, entry.name,
                      JS_NewCFunction(context, entry.function, entry.name, entry.argument_count));
  }
  return native;
}
