// SPDX-License-Identifier: MIT
#include "engine/site_settings.h"

#include <algorithm>
#include <cstdlib>

#include "engine/internal_pages.h"

using std::string;

static const char FILE_NAME[] = "site-settings.txt";
static const char OWN_PAGES[] = "supernova";

/* With more sites than this, the one that was changed the longest ago is forgotten. */
static constexpr size_t MAX_SITES = 200;

/* The file may have been edited by hand. */
static constexpr int MIN_ZOOM = 25;
static constexpr int MAX_ZOOM = 500;

/* Takes "www", "m" and "mobile" out of the name of a host: m.example.com is the same site as
 * www.example.com, and often only one of them exists for each view. The last two parts stay. */
static string without_variants(string host) {
  for (size_t start = 0;;) {
    const size_t end = host.find('.', start);
    if (end == string::npos || host.find('.', end + 1) == string::npos) {
      return host;
    }
    const string part = host.substr(start, end - start);
    if (part == "www" || part == "m" || part == "mobile") {
      host.erase(start, part.size() + 1);
    } else {
      start = end + 1;
    }
  }
}

/* The name under which the site of this address is kept, "" for an address without a host. */
static string site_of(const string &url) {
  if (is_internal_page(url)) {
    return OWN_PAGES;
  }
  const size_t scheme = url.find("://");
  if (scheme == string::npos) {
    return "";
  }
  const size_t start = scheme + 3;
  return without_variants(url.substr(start, url.find_first_of("/?#", start) - start));
}

SiteSettings SiteSettingsStore::of(const string &url) {
  read_file();
  const string site = site_of(url);
  for (const Entry &entry : entries_) {
    if (entry.site == site) {
      return entry.settings;
    }
  }
  return {};
}

void SiteSettingsStore::set(const string &url, const SiteSettings &settings) {
  read_file();
  const string site = site_of(url);
  if (site.empty()) {
    return;
  }
  const auto is_this_site = [&](const Entry &entry) { return entry.site == site; };
  entries_.erase(std::remove_if(entries_.begin(), entries_.end(), is_this_site), entries_.end());
  if (!settings.are_usual()) {
    entries_.push_back({site, settings});
  }
  if (entries_.size() > MAX_SITES) {
    entries_.erase(entries_.begin());
  }
  write_file();
}

/* ---- the file ---- */

/* Takes the first word off the line. */
static string take_word(string &line) {
  const size_t end = std::min(line.find(' '), line.size());
  const string word = line.substr(0, end);
  line.erase(0, end + 1);
  return word;
}

void SiteSettingsStore::read_file() {
  if (was_read_) {
    return;
  }
  was_read_ = true;
  unsigned size = 0;
  char *file = (char *)host_.read_file(FILE_NAME, &size);
  if (!file) {
    return;
  }
  const string text(file, size);
  host_.release(file);
  for (size_t start = 0; start < text.size();) {
    const size_t end = std::min(text.find('\n', start), text.size());
    string line = text.substr(start, end - start);
    start = end + 1;

    Entry entry;
    entry.site = take_word(line);
    const int zoom = atoi(take_word(line).c_str());
    if (!entry.site.empty() && zoom) {
      entry.settings.zoom = std::max(MIN_ZOOM, std::min(zoom, MAX_ZOOM));
      entry.settings.wants_desktop_site = line == "desktop";
      entries_.push_back(std::move(entry));
    }
  }
}

void SiteSettingsStore::write_file() const {
  string text;
  for (const Entry &entry : entries_) {
    text += entry.site + ' ' + std::to_string(entry.settings.zoom) +
            (entry.settings.wants_desktop_site ? " desktop\n" : " mobile\n");
  }
  host_.write_file(FILE_NAME, text.data(), (unsigned)text.size());
}
