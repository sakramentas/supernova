// SPDX-License-Identifier: MIT
#include "engine/document_updater.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "engine/log.h"

namespace {

/* So long after the last key the page is laid out again. */
constexpr unsigned TYPING_PAUSE_MS = 350;

constexpr unsigned MAX_REST_MS = 10000;

/* A person has pressed a button that leads away from the page. If the page is still there after
 * this, it was only a touch. */
constexpr unsigned LEAVING_PAUSE_MS = 5000;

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
  script_.start_time_limit();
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
  } else if ((page_.needs_reflow || view_.layout_is_incomplete()) && !page_.layout_is_hopeless) {
    last_parse_ms_ = 0;
    lay_out();
  }
  is_updating_ = false;
}

void DocumentUpdater::set_html(const char *html, size_t size) {
  page_.new_html.assign(html, size);
  page_.has_new_html = true;
}

void DocumentUpdater::lay_out_new_document() {
  const unsigned started_at = host_.ticks();
  ++page_.snapshots;
  view_.set_html(page_.new_html.data(), (unsigned)page_.new_html.size());
  page_.has_new_html = false;
  page_.new_html.clear();
  last_parse_ms_ = host_.ticks() - started_at;
  lay_out();
}

void DocumentUpdater::lay_out() {
  const unsigned started_at = host_.ticks();
  page_.needs_reflow = false;
  ++page_.layouts;
  view_.layout();
  const float max_scroll_top = view_.document_height() - (float)view_.height;
  const float old_scroll_top = page_.scroll_top_to_restore * view_.zoom();
  if (old_scroll_top > 0 && max_scroll_top >= old_scroll_top) {
    view_.scroll_to(old_scroll_top);
    page_.scroll_top_to_restore = 0;
  }
  presenter_.request_repaint();

  const unsigned done_at = host_.ticks();
  last_layout_ms_ = done_at - started_at;
  /* As long as the work took: a page that changes all the time may have half of the time, not all
   * of it. */
  page_.last_layout_at = done_at;
  page_.rest_after_layout_ms = std::min(last_parse_ms_ + last_layout_ms_, MAX_REST_MS);

  if (!view_.layout_is_incomplete()) {
    return;
  }
  if (work_limit_.somebody_leaves()) {
    page_.rest_after_layout_ms = LEAVING_PAUSE_MS;
  } else {
    log_line(host_, "[engine] the layout of this page does not end: only a part of it is shown");
    page_.layout_is_hopeless = true;
  }
}

void DocumentUpdater::request_images() {
  /* An image can come before the call returns, and the layout after it may want others. */
  const std::vector<std::string> urls = std::exchange(view_.wanted_images, {});
  for (const std::string &url : urls) {
    script_.call("imageWanted", {JS_NewString(script_.context(), url.c_str())});
  }
}

void DocumentUpdater::set_image(const char *url, const void *data, size_t size) {
  // One layout barrier for the whole group of completed resources. A synchronous geometry
  // query also crosses this barrier, even inside an image load handler.
  if (view_.set_image(url, data, (unsigned)size)) {
    page_.needs_reflow = true;
  }
}
