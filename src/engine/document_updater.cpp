// SPDX-License-Identifier: MIT
#include "engine/document_updater.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace {

/* So long after the last key the page is laid out again. */
constexpr unsigned TYPING_PAUSE_MS = 350;

constexpr unsigned MAX_REST_MS = 3000;

} // namespace

/* ---- when ---- */

void DocumentUpdater::wait_for_typing_pause() {
  page_.is_typing = true;
  page_.typing_ends_at = host_.ticks() + TYPING_PAUSE_MS;
}

void DocumentUpdater::end_typing_pause() {
  page_.is_typing = false;
}

void DocumentUpdater::update_without_delay() {
  page_.is_typing = false;
  page_.rest_after_layout_ms = 0;
}

bool DocumentUpdater::update_if_due() {
  const unsigned now = host_.ticks();
  if (page_.is_typing && (int)(now - page_.typing_ends_at) >= 0) {
    page_.is_typing = false;
  }
  const bool has_rested = now - page_.last_layout_at >= page_.rest_after_layout_ms;
  if (page_.is_typing || !has_rested) {
    return false;
  }
  update();
  return true;
}

/* ---- what ---- */

void DocumentUpdater::update() {
  /* The runtime may ask for a size while it answers. */
  if (is_updating_ || !script_.is_running()) {
    return;
  }
  is_updating_ = true;
  script_.call("renderDocument");
  if (page_.has_new_html) {
    lay_out_new_document();
    request_images();
  }
  is_updating_ = false;
}

void DocumentUpdater::set_html(const char *html, size_t size) {
  page_.new_html.assign(html, size);
  page_.has_new_html = true;
}

void DocumentUpdater::lay_out_new_document() {
  const unsigned started_at = host_.ticks();
  view_.set_html(page_.new_html.data(), (unsigned)page_.new_html.size());
  const unsigned parsed_at = host_.ticks();

  view_.layout();
  const float max_scroll_top = view_.document_height() - (float)view_.height;
  if (page_.scroll_top_to_restore > 0 && max_scroll_top >= page_.scroll_top_to_restore) {
    view_.scroll_to(page_.scroll_top_to_restore);
    page_.scroll_top_to_restore = 0;
  }
  page_.has_new_html = false;
  page_.new_html.clear();
  presenter_.request_repaint();

  const unsigned done_at = host_.ticks();
  last_parse_ms_ = parsed_at - started_at;
  last_layout_ms_ = done_at - parsed_at;
  /* As long as the work took: a page that changes all the time may have half of the time, not all
   * of it. */
  page_.last_layout_at = done_at;
  page_.rest_after_layout_ms = std::min(done_at - started_at, MAX_REST_MS);
}

void DocumentUpdater::request_images() {
  /* An image can come before the call returns, and the layout after it may want others. */
  const std::vector<std::string> urls = std::exchange(view_.wanted_images, {});
  for (const std::string &url : urls) {
    script_.call("imageWanted", {JS_NewString(script_.context(), url.c_str())});
  }
}

void DocumentUpdater::set_image(const char *url, const void *data, size_t size) {
  view_.set_image(url, data, (unsigned)size);
  /* Its size may move everything else. A new document is laid out anyway. */
  if (!page_.has_new_html) {
    view_.layout();
    presenter_.request_repaint();
  }
}
