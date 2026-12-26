// SPDX-License-Identifier: MIT
#include "engine/site_app.h"

#include <algorithm>

#include "engine/internal_pages.h"
#include "engine/view.h"

using std::string;

static const char TOOLBAR_CHOICE_FILE[] = "toolbar.txt";

/* A small text file of the package, without the line end that editors leave. "" if it is missing.
 */
static string read_text_file(const EngineHost &host, const char *name) {
  unsigned size = 0;
  char *file = (char *)host.read_file(name, &size);
  if (!file) {
    return "";
  }
  string text(file, size);
  host.release(file);
  while (!text.empty() && (unsigned char)text.back() <= ' ') {
    text.pop_back();
  }
  return text;
}

SiteApp read_site_app(const EngineHost &host) {
  SiteApp app;
  app.home_url = read_text_file(host, "site.txt");
  const bool is_web_site = !app.home_url.empty() && !is_internal_page(app.home_url);
  if (is_web_site) {
    app.name = read_text_file(host, "name.txt");
    app.hides_toolbar = read_text_file(host, TOOLBAR_CHOICE_FILE) == "hidden";
  }
  return app;
}

void save_toolbar_choice(const EngineHost &host, const string &choice) {
  host.write_file(TOOLBAR_CHOICE_FILE, choice.data(), (unsigned)choice.size());
}

static string html_escaped(const string &text) {
  string html;
  for (char c : text) {
    if (c == '<') {
      html += "&lt;";
    } else if (c == '&') {
      html += "&amp;";
    } else {
      html += c;
    }
  }
  return html;
}

/* The colours are VOID_BLACK and TEXT of ui/theme.h. */
void show_splash(const EngineHost &host, View &view, const string &name) {
  unsigned size = 0;
  void *icon = host.read_file("tile.png", &size);
  view.set_image("tile.png", icon, size);
  if (icon) {
    host.release(icon);
  }

  const int half_of_icon_and_name = 190;
  const int top = std::max(20, view.height / 2 - half_of_icon_and_name);
  const string html = "<!DOCTYPE html><html>"
                      "<body style=\"margin:0;padding-top:" +
                      std::to_string(top) +
                      "px;background:#0a0a0e;color:#ffffff;text-align:center;"
                      "font-family:Inter,sans-serif\">"
                      "<img src=\"tile.png\" style=\"width:176px;height:176px\">"
                      "<p style=\"margin:22px 0;font-size:32px\">" +
                      html_escaped(name) + "</p></body></html>";
  view.set_html(html.data(), (unsigned)html.size());
  view.layout();
}
