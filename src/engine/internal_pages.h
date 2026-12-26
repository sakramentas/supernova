// SPDX-License-Identifier: MIT
//
// The browser's own pages. Inside the program they are files at app://local/...; people see and
// type them as supernova://...
//
//   app://local/home.html             supernova://home
//   app://local/home.html#favorites   supernova://favorites   (and media, settings, videos, tv)
//   app://local/demos/vue.html        supernova://demos/vue
#pragma once
#include <string>

extern const char HOME_PAGE[];

// The tabs of the home page, in the order of the navigation bar.
enum class HomeTab { None = -1, Home, Favorites, Media, Settings, Count };

bool is_internal_page(const std::string &url);

// The tab that this address belongs to, or HomeTab::None for every other page.
HomeTab home_tab_of(const std::string &url);
// The address inside the program.
std::string home_tab_url(HomeTab tab);

// Returns "" if the address is not an internal page.
std::string to_supernova_address(const std::string &url);
// Returns "" if the text does not begin with supernova://
std::string from_supernova_address(const std::string &typed);
