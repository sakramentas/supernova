/* SPDX-License-Identifier: MIT */
#include "test.h"
#include "fake_unit.h"
#include "host/app/files.h"
#include "host/app/language.h"
#include "host/site_apps/installed.h"
#include "host/site_apps/package.h"
#include "host/site_apps/places.h"
#include "host/site_apps/progress.h"
#include "host/site_apps/site_app_name.h"
#include "host/util/strings.h"

#include <stdio.h>

#define APPS "\\HDD3\\Qt\\"
#define BROWSER APPS "0x000000E3\\app\\"

SiteAppProgress site_app_progress; /* site_apps.c has it in the program */

static const wchar_t MANIFEST[] = L"\uFEFF[Application]\n"
                                  L"PackageID = 0x000000E3\n"
                                  L"PartNumber = \"99000227AA\"\n"
                                  L"ApplicationVersion = 7\n"
                                  L"ViewProcessName = \"web.exe\"\n"
                                  L"ApplicationName = \"Supernova\"\n"
                                  L"ApplicationNameSort = \"other\"\n"
                                  L"[de]\n"
                                  L"ApplicationName = \"Supernova\"";

/* The text of a manifest in ASCII, without its byte order mark. The caller frees it. */
static char *narrow(const wchar_t *text, unsigned length) {
  char *copy = calloc(1, length + 1);
  for (unsigned i = 1; i < length; i++) {
    copy[i - 1] = (char)text[i];
  }
  return copy;
}

/* ---- Names ---- */

static const char *cleaned(const char *name) {
  static char clean[SITE_APP_NAME_SIZE];
  int length = site_app_clean_name(clean, name);
  expect_int(length, str_len(clean));
  return clean;
}

static void test_names(void) {
  test_case("a name cannot break the manifest");
  expect_text(cleaned("A \"B\"\nC"), "A  B  C");
  expect_text(cleaned(0), "");

  test_case("a name has 40 bytes at most");
  expect_text(cleaned("0123456789012345678901234567890123456789XYZ"),
              "0123456789012345678901234567890123456789");

  test_case("a name is not cut in the middle of a character");
  expect_text(cleaned("012345678901234567890123456789012345678\xc3\xa9"),
              "012345678901234567890123456789012345678");
  expect_text(cleaned("01234567890123456789012345678901234567\xc3\xa9"
                      "A"),
              "01234567890123456789012345678901234567\xc3\xa9");

  test_case("a name of broken UTF-8 does no harm");
  char broken[60];
  memset(broken, 0x80, sizeof broken);
  broken[sizeof broken - 1] = 0;
  expect_text(cleaned(broken), "");
}

/* ---- The manifest ---- */

static void test_manifest(void) {
  const unsigned length = sizeof MANIFEST / sizeof *MANIFEST - 1;
  ManifestValues values = {.id = 0xF2, .program = L"site-f2.exe", .name = L"News"};
  unsigned new_length = 0;

  test_case("the manifest of a site app differs from the browser's only where it must");
  wchar_t *made = manifest_for_site_app(MANIFEST, length, &values, &new_length);
  expect(made[0] == 0xFEFF);
  char *text = narrow(made, new_length);
  expect_text(text, "[Application]\n"
                    "PackageID = 0x000000F2\n"
                    "PartNumber = \"99000242AA\"\n"
                    "ApplicationVersion = 7\n"
                    "ViewProcessName = \"site-f2.exe\"\n"
                    "ApplicationName = \"News\"\n"
                    "ApplicationNameSort = \"other\"\n"
                    "[de]\n"
                    "ApplicationName = \"News\"");
  free(text);
  ihu_free(made);

  test_case("something else than a manifest is refused");
  expect(!manifest_for_site_app(L"PackageID = 1", 13, &values, &new_length));
  expect(!manifest_for_site_app(MANIFEST, 0, &values, &new_length));
}

/* ---- Packages ---- */

static BYTE icon_0[] = "large";
static BYTE icon_1[] = "small";
static BYTE icon_2[] = "wide";
static char site_url[] = "https://news.example/";

static SiteApp news_app(void) {
  return (SiteApp){
      .id = 0xF0,
      .name = "News",
      .url = site_url,
      .icons = {icon_0, icon_1, icon_2},
      .icon_sizes = {5, 5, 4},
  };
}

/* The browser as it is installed. The files are long enough to be copied in several blocks. */
static void install_browser(void) {
  static const char *const files[] = {"web.exe",
                                      "runtime.bin",
                                      "entities.bin",
                                      "font-regular.ttf",
                                      "font-semibold.ttf",
                                      "font-signs.ttf",
                                      "qml\\main.qml",
                                      "web\\media.html",
                                      "web\\streaming.html",
                                      "web\\shared\\supernova.css",
                                      "web\\media.js",
                                      "web\\home.html",
                                      "LICENSES.txt"};
  static char content[150000];
  for (unsigned i = 0; i < sizeof content; i++) {
    content[i] = (char)(i * 31 + i / 256);
  }
  for (unsigned i = 0; i < sizeof files / sizeof *files; i++) {
    char path[200];
    snprintf(path, sizeof path, BROWSER "%s", files[i]);
    fake_unit_put(path, content, sizeof content - i * 1000);
  }
  fake_unit_put(BROWSER "ManifestFile.ini", MANIFEST, sizeof MANIFEST - sizeof *MANIFEST);
}

static unsigned read32(const char *bytes) {
  unsigned value;
  memcpy(&value, bytes, sizeof value);
  return value;
}

/* The names in an archive whose files are not compressed, one per line, in their order. */
static const char *names_in_zip(const char *zip, unsigned size) {
  static char names[2000];
  unsigned at = 0;
  names[0] = 0;
  while (at + 30 < size && read32(zip + at) == 0x04034B50) {
    unsigned name_length = read32(zip + at + 26) & 0xFFFF;
    strncat(names, zip + at + 30, name_length);
    strcat(names, "\n");
    at += 30 + name_length + read32(zip + at + 18);
  }
  return names;
}

static void test_package(void) {
  static const char zip[] = "\\HDD3\\homebrew\\Supernova\\0x000000F0.zip";
  SiteApp app = news_app();
  wchar_t path[SITE_APP_PATH_SIZE];
  unsigned size = 0;
  install_browser();
  files_write(LANGUAGE_FILE, "pt-BR", 5);
  language_load();

  test_case("a package has the program, what it needs, and what makes the site app its own");
  fake_unit_put("\\HDD3\\.keep", "", 0);
  place_of_package(path, app.id);
  expect(package_write(&app, path));
  char *bytes = fake_unit_get(zip, &size);
  expect(bytes != 0);
  expect_text(names_in_zip(bytes, size),
              "ManifestFile.ini\norigin.txt\nsite-f0.exe\nruntime.bin\nentities.bin\n"
              "font-regular.ttf\nfont-semibold.ttf\nfont-signs.ttf\nqml/main.qml\n"
              "web/media.html\nweb/media.js\nweb/streaming.html\n"
              "web/shared/supernova.css\nLICENSES.txt\n"
              "name.txt\nsite.txt\nlanguage.txt\napp_pane.png\nicon.png\nmini.png\ntile.png\n");
  free(bytes);

  test_case("the progress of packing ends near 100");
  expect(site_app_progress.percent >= 99 && site_app_progress.percent <= 100);

  test_case("a package that does not fit on the disk is deleted, and the reason is kept");
  fake_unit_put("\\HDD3\\homebrew\\Supernova\\0x000000F1.zip", "", 0);
  app.id = 0xF1;
  place_of_package(path, app.id);
  fake_unit_limit_disk(200000);
  expect(!package_write(&app, path));
  fake_unit_limit_disk(-1);
  expect(!fake_unit_has("\\HDD3\\homebrew\\Supernova\\0x000000F1.zip"));
  expect_int(site_app_progress.detail, 112);
}

static void test_folder(void) {
  SiteApp app = news_app();
  unsigned size = 0;
  app.id = 0xF3;

  test_case("a site app that does not fit on the disk leaves nothing behind");
  fake_unit_limit_disk(200000);
  expect(!package_write_to_folder(&app));
  fake_unit_limit_disk(-1);
  expect(!fake_unit_has(APPS "0x000000F3"));

  test_case("a site app can be put in its place without the installer");
  expect(package_write_to_folder(&app));
  char *url = fake_unit_get(APPS "0x000000F3\\app\\site.txt", &size);
  expect_text(url, site_url);
  free(url);
  expect(fake_unit_has(APPS "0x000000F3\\data"));
  expect(fake_unit_has(APPS "0x000000F3\\app\\web\\shared\\supernova.css"));
  expect(!fake_unit_has(APPS "0x000000F3\\app\\web\\home.html"));
  expect_int(installed_version(0xF3), 7);

  test_case("nothing is put over an app that is there already");
  expect(!package_write_to_folder(&app));
  expect(fake_unit_has(APPS "0x000000F3\\app\\ManifestFile.ini"));
}

/* ---- Apps that are installed ---- */

static void test_installed(void) {
  static const char old[] = "Sensus Web made this app from a site. It may take it away again.\n";

  test_case("an app that this browser has made is recognised");
  expect(installed_is_site_app(0xF3));

  test_case("an app from the time when the browser was called Sensus Web is recognised");
  fake_unit_put(APPS "0x000000F4\\app\\origin.txt", old, sizeof old - 1);
  expect(installed_is_site_app(0xF4));

  test_case("an app that somebody else has made is left alone");
  fake_unit_put(APPS "0x000000F5\\app\\origin.txt", "Made by hand", 12);
  fake_unit_put(APPS "0x000000F6\\app\\ManifestFile.ini", MANIFEST, sizeof MANIFEST);
  expect(!installed_is_site_app(0xF5));
  expect(!installed_is_site_app(0xF6));

  test_case("an app outside the range of site apps is none, even if it says so");
  fake_unit_put(APPS "0x000000E5\\app\\origin.txt", old, sizeof old - 1);
  expect(!installed_is_site_app(0xE5));
  expect(!installed_is_site_app(0xE3));

  test_case("a new app gets an id of which nothing is left on the drives");
  fake_unit_put("\\SD\\Qt\\APPICON\\0x000000F0001.png", "", 0);
  fake_unit_put("\\HDD7\\Qt\\0x000000F1\\x", "", 0);
  expect_int(installed_free_id(), 0xF2);
  fake_unit_put(APPS "0x000000F2\\x", "", 0);
  expect_int(installed_free_id(), 0xF7);
  fake_unit_put(APPS "0x000000F7\\x", "", 0);
  expect_int(installed_free_id(), 0);
}

void test_site_apps(void) {
  test_names();
  test_manifest();
  test_package();
  test_folder();
  test_installed();
}
