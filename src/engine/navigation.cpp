// SPDX-License-Identifier: MIT
#include "engine/navigation.h"

#include <algorithm>

#include "engine/address.h"

using std::string;

namespace {

const char MEDIA_PAGE[] = "app://local/media.html";
const char STREAMING_PAGE[] = "app://local/streaming.html";

/* The progress line of the toolbar, in percent. */
constexpr int PROGRESS_REQUESTED = 12;
constexpr int PROGRESS_ARRIVED = 50;
constexpr int PROGRESS_DONE = 100;

} // namespace

/* ---- asking for a page ---- */

void Navigation::open(const string &url, const char *post_body) {
  request(url, ADD_TO_HISTORY, post_body);
}

void Navigation::open_home() {
  if (page_.url != home_ || page_.is_error_page) {
    open(home_);
  }
}

void Navigation::reload() {
  open_in_place(page_.url);
}

void Navigation::open_in_place(const string &url) {
  request(url, KEEP_HISTORY);
}

bool Navigation::go_back(int pages) {
  if (pages < 1 || (size_t)pages > history_.size()) {
    return false;
  }
  request(history_[history_.size() - (size_t)pages].url, pages);
  return true;
}

void Navigation::request(const string &url, int history_step, const char *post_body) {
  awaited_serial_ = ++last_serial_;
  history_step_ = history_step;
  shell_.set_progress(PROGRESS_REQUESTED);

  const char *stand_in = nullptr;
  if (is_media_url(url)) {
    stand_in = MEDIA_PAGE;
  } else if (needs_explanation(url)) {
    stand_in = STREAMING_PAGE;
  }
  const int options = (history_step > 0 ? REQUEST_ALLOW_CACHED : 0) |
                      (site_settings_.of(url).wants_desktop_site ? REQUEST_DESKTOP_SITE : 0);
  if (stand_in) {
    represented_url_ = url;
    host_.navigate(stand_in, awaited_serial_, options, nullptr);
  } else {
    represented_url_.clear();
    host_.navigate(url.c_str(), awaited_serial_, options, post_body);
  }
}

/* The explanation comes once for each service. Whoever goes on from there gets the site itself. */
bool Navigation::needs_explanation(const string &url) {
  const char *service = locked_streaming_service(url);
  if (!service || std::count(explained_services_.begin(), explained_services_.end(), service)) {
    return false;
  }
  explained_services_.push_back(service);
  return true;
}

void Navigation::stop() {
  awaited_serial_ = 0;
  page_.is_loaded = true;
  shell_.set_progress(PROGRESS_DONE);
}

/* ---- a page has come ---- */

void Navigation::open_media_page(const char *url) {
  represented_url_ = url;
  host_.navigate(MEDIA_PAGE, awaited_serial_, 0, nullptr);
}

Navigation::Arrival Navigation::arrive(const char *url, bool is_error_page) {
  Arrival arrival;
  arrival.is_stand_in = !represented_url_.empty() && !is_error_page;
  arrival.url = arrival.is_stand_in ? represented_url_ : url;
  represented_url_.clear();
  awaited_serial_ = 0;
  shell_.set_progress(PROGRESS_ARRIVED);

  if (history_step_ == ADD_TO_HISTORY) {
    const bool is_worth_returning = !page_.url.empty() && !page_.is_error_page;
    if (is_worth_returning && page_.url != arrival.url) {
      history_.push_back({page_.url, view_.scroll_top / view_.zoom()});
    }
  } else if (history_step_ > 0 && (size_t)history_step_ <= history_.size()) {
    const size_t remaining = history_.size() - (size_t)history_step_;
    arrival.scroll_top_to_restore = history_[remaining].scroll_top;
    history_.resize(remaining);
  }
  return arrival;
}

/* ---- the toolbar ---- */

void Navigation::update_toolbar() {
  const bool can_go_back = page_.has_own_history || !history_.empty();
  shell_.set_page(page_.url, page_.title, can_go_back, page_.is_saved);
}

void Navigation::update_progress() {
  if (is_waiting_for_page() || page_.is_loaded) {
    return;
  }
  if (page_.requests_answered >= page_.requests_sent) {
    page_.is_loaded = true;
    shell_.set_progress(PROGRESS_DONE);
    return;
  }
  shell_.set_progress(PROGRESS_ARRIVED + (PROGRESS_DONE - PROGRESS_ARRIVED) *
                                             page_.requests_answered / page_.requests_sent);
}
