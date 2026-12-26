// SPDX-License-Identifier: MIT
#include "media/url.h"

using std::string;

static bool has_scheme(const string &link) {
  size_t scheme_end = link.find("://");
  return scheme_end != string::npos && scheme_end < link.find_first_of("/?#");
}

// Takes the "." and ".." out of a path.
static string resolve_dots(const string &path) {
  string resolved;
  size_t at = 0;
  while (at < path.size()) {
    size_t end = path.find('/', at + 1);
    bool last = end == string::npos;
    if (last) {
      end = path.size();
    }
    string part = path.substr(at, end - at); // with the slash before it
    if (part == "/..") {
      resolved.erase(resolved.empty() ? 0 : resolved.rfind('/'));
    }
    if (part != "/.." && part != "/.") {
      resolved += part;
    } else if (last) {
      resolved += '/';
    }
    at = end;
  }
  return resolved;
}

string join_url(const string &base, const string &link) {
  if (link.empty()) {
    return base;
  }
  if (has_scheme(link)) {
    return link;
  }
  if (link.compare(0, 2, "//") == 0) {
    return base.substr(0, base.find(':') + 1) + link;
  }

  size_t scheme_end = base.find("://");
  size_t site_end = scheme_end == string::npos ? 0 : base.find_first_of("/?#", scheme_end + 3);
  string site = base.substr(0, site_end);
  string path = "/";
  if (site_end != string::npos) {
    path = base.substr(site_end, base.find_first_of("?#", site_end) - site_end);
  }
  if (path.empty()) { // https://example.com?query
    path = "/";
  }
  if (link[0] == '?') {
    return site + path + link;
  }

  size_t path_end = link.find_first_of("?#");
  string link_path = link.substr(0, path_end);
  string rest = path_end == string::npos ? "" : link.substr(path_end);
  if (link[0] != '/') {
    link_path = path.substr(0, path.rfind('/') + 1) + link_path;
  }
  return site + resolve_dots(link_path) + rest;
}
