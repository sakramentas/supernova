// SPDX-License-Identifier: MIT
#include "engine/internal_pages.h"

const char HOME_PAGE[] = "app://local/home.html";

namespace {

const std::string INTERNAL = "app://local/";
const std::string SHOWN = "supernova://";
const std::string PAGE_SUFFIX = ".html";

// What the home page can show, each at #name. The first ones are the tabs in their order.
struct HomeView {
  const char *name;
  HomeTab tab;
};

constexpr HomeView HOME_VIEWS[] = {
    {"home", HomeTab::Home},         {"favorites", HomeTab::Favorites}, {"media", HomeTab::Media},
    {"settings", HomeTab::Settings}, {"videos", HomeTab::Media},        {"tv", HomeTab::Media},
    {"add", HomeTab::Home},
};

bool starts_with(const std::string &text, const std::string &with) {
  return text.compare(0, with.size(), with) == 0;
}

const HomeView *find_view(const std::string &name) {
  for (const HomeView &view : HOME_VIEWS) {
    if (name == view.name) {
      return &view;
    }
  }
  return nullptr;
}

// The view that a home page address names, or nullptr for every other page.
const HomeView *view_of(const std::string &url) {
  if (!starts_with(url, HOME_PAGE)) {
    return nullptr;
  }
  std::string rest = url.substr(sizeof HOME_PAGE - 1);
  if (rest.empty() || rest == "#") {
    return &HOME_VIEWS[0];
  }
  return rest[0] == '#' ? find_view(rest.substr(1)) : nullptr;
}

} // namespace

bool is_internal_page(const std::string &url) {
  return starts_with(url, "app://");
}

HomeTab home_tab_of(const std::string &url) {
  const HomeView *view = view_of(url);
  return view ? view->tab : HomeTab::None;
}

std::string home_tab_url(HomeTab tab) {
  int index = tab == HomeTab::None ? 0 : (int)tab;
  return std::string(HOME_PAGE) + "#" + HOME_VIEWS[index].name;
}

std::string to_supernova_address(const std::string &url) {
  if (!starts_with(url, INTERNAL)) {
    return "";
  }
  if (const HomeView *view = view_of(url)) {
    return SHOWN + view->name;
  }
  std::string path = url.substr(INTERNAL.size());
  path = path.substr(0, path.find_first_of("?#"));
  if (path.size() > PAGE_SUFFIX.size() &&
      path.compare(path.size() - PAGE_SUFFIX.size(), PAGE_SUFFIX.size(), PAGE_SUFFIX) == 0) {
    path.resize(path.size() - PAGE_SUFFIX.size());
  }
  return SHOWN + path;
}

std::string from_supernova_address(const std::string &typed) {
  if (!starts_with(typed, SHOWN)) {
    return "";
  }
  std::string name = typed.substr(SHOWN.size());
  while (!name.empty() && name.back() == '/') {
    name.pop_back();
  }
  if (name.empty()) {
    return HOME_PAGE;
  }
  if (find_view(name)) {
    return std::string(HOME_PAGE) + "#" + name;
  }
  bool is_file = name.find('.', name.find_last_of('/') + 1) != std::string::npos;
  return INTERNAL + name + (is_file ? "" : PAGE_SUFFIX);
}
