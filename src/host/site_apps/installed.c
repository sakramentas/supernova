/* SPDX-License-Identifier: MIT */
#include "host/site_apps/installed.h"
#include "host/host.h"
#include "host/site_apps/places.h"
#include "host/util/strings.h"

const char ORIGIN_TEXT[] = "Supernova made this app from a site. It may take it away again.\n";

/* How origin.txt of a site app begins. The browser was called Sensus Web before it was called
 * Supernova. The apps that it made then are on people's units and must still be listed, updated
 * and removed, so the old name has to stay here for ever. An update writes the new one. */
static const char *const ORIGINS[] = {
    "Supernova made this app from a site.",
    "Sensus Web",
};

static int is_digit_at(const wchar_t *text, DWORD length, DWORD at) {
  return at < length && text[at] >= L'0' && text[at] <= L'9';
}

unsigned installed_version(unsigned id) {
  static const wchar_t key[] = L"ApplicationVersion = ";
  const DWORD key_length = sizeof key / sizeof *key - 1;
  wchar_t path[SITE_APP_PATH_SIZE];
  DWORD size = 0;
  place_of_app(path, id, L"\\app\\ManifestFile.ini");
  wchar_t *manifest = ihu_read_file(path, &size);
  if (!manifest) {
    return 0;
  }
  DWORD length = size / sizeof *manifest;
  unsigned version = 0;
  for (DWORD at = 0; at + key_length < length && !version; at++) {
    if (memcmp(manifest + at, key, key_length * sizeof *key)) {
      continue;
    }
    for (DWORD digit = at + key_length; is_digit_at(manifest, length, digit); digit++) {
      version = version * 10 + (unsigned)(manifest[digit] - L'0');
    }
  }
  ihu_free(manifest);
  return version;
}

char *installed_text(unsigned id, const wchar_t *file) {
  wchar_t rest[60];
  wchar_t path[SITE_APP_PATH_SIZE];
  DWORD size = 0;
  wsprintfW(rest, L"\\app\\%s", file);
  place_of_app(path, id, rest);
  char *text = ihu_read_file(path, &size);
  while (text && size && (unsigned char)text[size - 1] <= ' ') {
    text[--size] = 0;
  }
  return text;
}

int installed_is_site_app(unsigned id) {
  int may_be_one = id >= FIRST_SITE_APP_ID && id < FIRST_SITE_APP_ID + MAX_SITE_APPS;
  if (!may_be_one || id == host_package_id()) {
    return 0;
  }
  char *origin = installed_text(id, L"" ORIGIN_FILE);
  int is_ours = 0;
  for (unsigned i = 0; origin && i < sizeof ORIGINS / sizeof *ORIGINS; i++) {
    is_ours |= str_starts_with(origin, ORIGINS[i]);
  }
  ihu_free(origin);
  return is_ours;
}

/* Whether nothing is left of an app with this id. A picture alone may belong to an app from
 * elsewhere, so then the id is taken too. */
static int is_free(unsigned id) {
  wchar_t folder[SITE_APP_PATH_SIZE];
  wchar_t icon[SITE_APP_PATH_SIZE];
  wchar_t unpacking[SITE_APP_PATH_SIZE];
  place_of_app(folder, id, L"");
  place_of_launcher_icon(icon, id, 0);
  place_of_unpacking(unpacking, id);
  return id != host_package_id() && !ihu_file_exists(folder) && !ihu_file_exists(icon) &&
         !ihu_file_exists(unpacking);
}

unsigned installed_free_id(void) {
  for (unsigned id = FIRST_SITE_APP_ID; id < FIRST_SITE_APP_ID + MAX_SITE_APPS; id++) {
    if (is_free(id)) {
      return id;
    }
  }
  return 0;
}
