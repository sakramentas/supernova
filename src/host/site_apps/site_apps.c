/* SPDX-License-Identifier: MIT */
#include "host/site_apps/site_apps.h"
#include "host/host.h"
#include "host/site_apps/installed.h"
#include "host/site_apps/installer.h"
#include "host/site_apps/package.h"
#include "host/site_apps/places.h"
#include "host/site_apps/progress.h"
#include "host/site_apps/site_app_name.h"
#include "host/util/string_builder.h"
#include "host/util/wide_strings.h"

SiteAppProgress site_app_progress;

typedef struct Order {
  int command; /* SITE_APP_INSTALL, SITE_APP_REMOVE or SITE_APP_UPDATE */
  SiteApp app; /* for SITE_APP_REMOVE only the id */
} Order;

static void order_free(Order *order) {
  for (int i = 0; i < SITE_APP_ICONS; i++) {
    ihu_free(order->app.icons[i]);
  }
  ihu_free(order->app.url);
  ihu_free(order);
}

/* ---- The worker thread ---- */

static int remove_app(unsigned id) {
  int result = installer_remove(id);
  if (result == SITE_APP_DONE) {
    for (int i = 0; i < LAUNCHER_ICONS; i++) {
      wchar_t path[SITE_APP_PATH_SIZE];
      place_of_launcher_icon(path, id, i);
      DeleteFileW(path);
    }
  }
  return result;
}

/* QtArbiter writes the pictures for the unit's list of apps. If one is missing, this does it. */
static void write_missing_launcher_icon(const SiteApp *app, int which) {
  wchar_t path[SITE_APP_PATH_SIZE];
  DWORD written = 0;
  place_of_launcher_icon(path, app->id, which);
  if (ihu_file_exists(path)) {
    return;
  }
  HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (file == INVALID_HANDLE_VALUE) {
    ihu_log(L"[site app] %s: error %u", path, GetLastError());
    return;
  }
  WriteFile(file, app->icons[0], app->icon_sizes[0], &written, 0);
  CloseHandle(file);
  ihu_log(L"[site app] %s was missing: %u of %u bytes", path, written, app->icon_sizes[0]);
}

/* The installer has not made the new app, but nothing is wrong with the package. */
static int may_do_without_installer(int result) {
  return result == SITE_APP_ERROR_REFUSED || result == SITE_APP_ERROR_ROLLED_BACK ||
         result == SITE_APP_ERROR_NO_INSTALLER;
}

/* Puts the files in their place. The unit looks through the folders when it starts. This is for
 * new apps only: their id is free, so nothing that belongs to anybody is touched. */
static int install_without_installer(const SiteApp *app, int installer_result) {
  int detail = site_app_progress.detail;
  ihu_log(L"[site app] QtArbiter ended with %d, %d: the files are put there without it",
          installer_result, detail);
  site_app_progress.percent = 0;
  site_app_progress.state = SITE_APP_PACKING;
  int is_done = package_write_to_folder(app);
  site_app_progress.detail = detail; /* what the installer said is of more interest */
  return is_done ? SITE_APP_AFTER_RESTART : installer_result;
}

/* Installs a new app or updates one. */
static int install_app(const SiteApp *app, int is_new) {
  wchar_t package[SITE_APP_PATH_SIZE];
  place_of_package(package, app->id);
  if (!package_write(app, package)) {
    return SITE_APP_ERROR_DISK;
  }
  site_app_progress.percent = 0;
  site_app_progress.state = SITE_APP_INSTALLING;
  unsigned version = installed_version(host_package_id());
  int result = installer_install(app->id, package, version, is_new);
  if (is_new && may_do_without_installer(result)) {
    DeleteFileW(package);
    result = install_without_installer(app, result);
  }
  if (result == SITE_APP_DONE || result == SITE_APP_AFTER_RESTART) {
    for (int i = 0; i < LAUNCHER_ICONS; i++) {
      write_missing_launcher_icon(app, i);
    }
  } else if (result != SITE_APP_ERROR_NO_ANSWER) { /* else the installer may still be at work */
    DeleteFileW(package);
  }
  return result;
}

static DWORD carry_out(void *order_) {
  Order *order = order_;
  unsigned id = order->app.id;
  int result = order->command == SITE_APP_REMOVE
                   ? remove_app(id)
                   : install_app(&order->app, order->command == SITE_APP_INSTALL);
  ihu_log(L"[site app] order %d for 0x%x ends with %d, %d", order->command, id, result,
          site_app_progress.detail);
  order_free(order);
  __atomic_store_n(&site_app_progress.state, result, __ATOMIC_RELEASE);
  return 0;
}

/* ---- The engine's thread ---- */

/* A site app does not make others. */
static int is_site_app_itself(void) {
  unsigned id = host_package_id();
  return id >= FIRST_SITE_APP_ID && id < FIRST_SITE_APP_ID + MAX_SITE_APPS;
}

static int is_working(void) {
  return site_app_progress.state == SITE_APP_PACKING ||
         site_app_progress.state == SITE_APP_INSTALLING;
}

static void copy_icons(SiteApp *app, const void *const *icons, const unsigned *icon_sizes) {
  for (int i = 0; i < SITE_APP_ICONS; i++) {
    app->icons[i] = ihu_alloc(icon_sizes[i] + 1);
    if (app->icons[i]) {
      memcpy(app->icons[i], icons[i], icon_sizes[i]);
      app->icon_sizes[i] = icon_sizes[i];
    }
  }
}

static void read_icons(SiteApp *app) {
  for (int i = 0; i < SITE_APP_ICONS; i++) {
    wchar_t folder[SITE_APP_PATH_SIZE];
    wchar_t path[SITE_APP_PATH_SIZE];
    DWORD size = 0;
    place_of_app(folder, app->id, L"\\app\\");
    wide_path(path, folder, SITE_APP_ICON_FILES[i], SITE_APP_PATH_SIZE);
    app->icons[i] = ihu_read_file(path, &size);
    app->icon_sizes[i] = size;
  }
}

/* Whether the app has everything that a package needs. */
static int is_complete(const SiteApp *app) {
  int complete = app->name[0] && app->url && str_starts_with(app->url, "https://");
  for (int i = 0; i < SITE_APP_ICONS; i++) {
    complete = complete && app->icons[i];
  }
  return complete;
}

static int describe_new_app(SiteApp *app, const char *name, const char *url,
                            const void *const *icons, const unsigned *icon_sizes) {
  site_app_clean_name(app->name, name);
  app->url = url ? str_dup(url) : 0;
  copy_icons(app, icons, icon_sizes);
  return is_complete(app);
}

/* An update always brings the browser's program. The name and the pictures may be new as well. */
static int describe_update(SiteApp *app, const char *name, const void *const *icons,
                           const unsigned *icon_sizes) {
  if (site_app_clean_name(app->name, name) == 0) {
    char *old_name = installed_text(app->id, L"" SITE_APP_NAME_FILE);
    site_app_clean_name(app->name, old_name);
    ihu_free(old_name);
  }
  app->url = installed_text(app->id, L"" SITE_APP_URL_FILE);
  if (icon_sizes[0]) {
    copy_icons(app, icons, icon_sizes);
  } else {
    read_icons(app);
  }
  return is_complete(app);
}

/* Ends an order that has not begun. */
static int refuse(Order *order, int error) {
  if (order) {
    order_free(order);
  }
  site_app_progress.state = error;
  return 1;
}

int site_apps_command(int command, unsigned id, const char *name, const char *url,
                      const void *const *icons, const unsigned *icon_sizes) {
  if (is_working()) {
    return 0;
  }
  site_app_progress.detail = 0;
  site_app_progress.percent = 0;
  site_app_progress.app_id = id;
  int is_new = command == SITE_APP_INSTALL;
  if (!command || is_site_app_itself() || (!is_new && !installed_is_site_app(id))) {
    return refuse(0, SITE_APP_ERROR_REFUSED);
  }
  if (is_new) {
    id = installed_free_id();
    site_app_progress.app_id = id;
    if (!id) {
      return refuse(0, SITE_APP_ERROR_NO_SLOT);
    }
  }
  Order *order = ihu_alloc(sizeof *order);
  if (!order) {
    return refuse(0, SITE_APP_ERROR_DISK);
  }
  order->command = command;
  order->app.id = id;
  int is_described = 1;
  if (is_new) {
    is_described = describe_new_app(&order->app, name, url, icons, icon_sizes);
  } else if (command == SITE_APP_UPDATE) {
    is_described = describe_update(&order->app, name, icons, icon_sizes);
  }
  if (!is_described) {
    return refuse(order, SITE_APP_ERROR_DISK);
  }
  site_app_progress.state = SITE_APP_PACKING; /* before the thread can write the next state */
  if (!host_thread_start(carry_out, order)) {
    return refuse(order, SITE_APP_ERROR_DISK);
  }
  return 1;
}

/* ---- The list for the pages ---- */

enum {
  JSON_SIZE = 12000,
  /* An address that is as long as this is cut. */
  LONGEST_JSON_TEXT = 1000,
};

/* Appends "key":number with a comma behind it. */
static void append_number(StringBuilder *json, const char *key, long long number) {
  append(json, "\"");
  append(json, key);
  append(json, "\":");
  append_int(json, number);
  append(json, ",");
}

/* text may be 0. */
static void append_json_text(StringBuilder *json, const char *text) {
  unsigned start = json->length;
  append(json, "\"");
  for (; text && *text && json->length - start < LONGEST_JSON_TEXT; text++) {
    if ((unsigned char)*text < ' ') {
      continue;
    }
    if (*text == '"' || *text == '\\') {
      append(json, "\\");
    }
    append_char(json, *text);
  }
  append(json, "\"");
}

static void append_app(StringBuilder *json, unsigned id, unsigned own_version) {
  char *name = installed_text(id, L"" SITE_APP_NAME_FILE);
  char *url = installed_text(id, L"" SITE_APP_URL_FILE);
  append(json, "{");
  append_number(json, "id", id);
  append(json, "\"name\":");
  append_json_text(json, name);
  append(json, ",");
  append_number(json, "old", installed_version(id) < own_version);
  append(json, "\"url\":");
  append_json_text(json, url);
  append(json, "}");
  ihu_free(name);
  ihu_free(url);
}

char *site_apps_json(void) {
  char *buffer = ihu_alloc(JSON_SIZE);
  if (!buffer) {
    return 0;
  }
  StringBuilder json = string_builder(buffer, JSON_SIZE);
  append(&json, "{");
  append_number(&json, "state", __atomic_load_n(&site_app_progress.state, __ATOMIC_ACQUIRE));
  append_number(&json, "percent", site_app_progress.percent);
  append_number(&json, "detail", site_app_progress.detail);
  append_number(&json, "id", (int)site_app_progress.app_id);
  append_number(&json, "most", MAX_SITE_APPS);
  append(&json, "\"apps\":[");
  unsigned own_version = installed_version(host_package_id());
  int is_first = 1;
  for (unsigned id = FIRST_SITE_APP_ID; id < FIRST_SITE_APP_ID + MAX_SITE_APPS; id++) {
    if (installed_is_site_app(id)) {
      append(&json, is_first ? "" : ",");
      append_app(&json, id, own_version);
      is_first = 0;
    }
  }
  append(&json, "]}");
  return buffer;
}
