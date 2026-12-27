/* SPDX-License-Identifier: MIT
 *
 * What a person has set for single sites, in a small file: a line for each of them, for example
 * "example.org 125 desktop". The site that was changed last stands last.
 */
#pragma once

#include <string>
#include <vector>

#include "abi/engine_api.h"

struct SiteSettings {
  int zoom = 100; /* percent */
  /* The site is asked for the page that it has for computers, and gets the width of one. */
  bool wants_desktop_site = false;

  bool are_usual() const { return zoom == 100 && !wants_desktop_site; }
};

class SiteSettingsStore {
public:
  explicit SiteSettingsStore(const EngineHost &host) : host_(host) {}

  /* All pages of a site have the same settings, with and without www. in the address. */
  SiteSettings of(const std::string &url);
  void set(const std::string &url, const SiteSettings &settings);

private:
  struct Entry {
    std::string site;
    SiteSettings settings;
  };

  void read_file();
  void write_file() const;

  const EngineHost &host_;
  std::vector<Entry> entries_;
  bool was_read_ = false;
};
