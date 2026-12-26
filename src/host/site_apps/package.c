/* SPDX-License-Identifier: MIT */
#include "host/site_apps/package.h"
#include "host/app/language.h"
#include "host/host.h"
#include "host/net/net.h"
#include "host/site_apps/installed.h"
#include "host/site_apps/places.h"
#include "host/site_apps/progress.h"
#include "host/site_apps/zip_writer.h"
#include "host/util/coredll.h"
#include "host/util/string_builder.h"
#include "host/util/wide_strings.h"

enum { BLOCK_SIZE = 64 << 10, PROGRAM_NAME_SIZE = 24 };

#define COUNT(array) (sizeof(array) / sizeof *(array))

/* The files that a site app gets from the browser's own folder: the engine's data, and the pages
 * that a site app can show with everything that they load. The start page and the others stay
 * behind, as a site app begins with its site. tools/build/package.py makes the same packages on a
 * PC and has the same list of pages in SITE_APP_PAGES; keep the two in step. */
// clang-format off
static const char *const COPIED_FILES[] = {
    "runtime.bin",
    "entities.bin",
    "font-regular.ttf",
    "font-semibold.ttf",
    "font-signs.ttf",
    "qml/main.qml",
    "web/media.html",
    "web/media.js",
    "web/streaming.html",
    "web/shared/supernova.css",
    "LICENSES.txt",
};

// clang-format on

/* The folders of these files, parents first. */
static const wchar_t *const FOLDERS[] = {
    L"", L"\\data", L"\\app", L"\\app\\qml", L"\\app\\web", L"\\app\\web\\shared",
};

/* The pictures that the manifest names, and which of SiteApp.icons they are. */
static const struct {
  const char *name;
  int icon;
} PICTURES[] = {{"app_pane.png", 0}, {"icon.png", 0}, {"mini.png", 1}, {"tile.png", 2}};

const char *const SITE_APP_ICON_FILES[SITE_APP_ICONS] = {"app_pane.png", "mini.png", "tile.png"};

static const char MANIFEST_FILE[] = "ManifestFile.ini";

/* Packing one site app. The files go either into an archive or straight into a folder. */
typedef struct Packer {
  ZipWriter *zip;        /* 0: into the folder */
  const wchar_t *folder; /* with a backslash at its end */
  HANDLE file;           /* the present file in the folder */
  int has_failed;
  int files;
  unsigned bytes_copied;
  unsigned bytes_to_copy;
  BYTE *block; /* BLOCK_SIZE bytes for copying */
} Packer;

static void fail(Packer *packer, DWORD error) {
  site_app_progress.detail = (int)error;
  packer->has_failed = 1;
}

/* ---- One file ---- */

static void begin_file(Packer *packer, const char *name) {
  if (packer->zip) {
    zip_begin_file(packer->zip, name);
    return;
  }
  wchar_t path[SITE_APP_PATH_SIZE];
  wide_path(path, packer->folder, name, SITE_APP_PATH_SIZE);
  packer->file = CreateFileW(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (packer->file == INVALID_HANDLE_VALUE) {
    fail(packer, GetLastError());
  }
}

static void write_block(Packer *packer, const void *bytes, unsigned size) {
  DWORD written = 0;
  if (packer->has_failed) {
    return;
  }
  if (packer->zip) {
    zip_write(packer->zip, bytes, size);
    if (packer->zip->has_failed) {
      fail(packer, packer->zip->error);
    }
    return;
  }
  if (!WriteFile(packer->file, bytes, size, &written, 0) || written != size) {
    fail(packer, GetLastError());
  }
}

static void end_file(Packer *packer) {
  packer->files++;
  if (packer->zip) {
    zip_end_file(packer->zip);
    return;
  }
  if (packer->file == INVALID_HANDLE_VALUE) {
    return;
  }
  if (!FlushFileBuffers(packer->file)) {
    packer->has_failed = 1;
  }
  CloseHandle(packer->file);
  packer->file = INVALID_HANDLE_VALUE;
}

static void add_bytes(Packer *packer, const char *name, const void *bytes, unsigned size) {
  if (packer->has_failed) {
    return;
  }
  begin_file(packer, name);
  write_block(packer, bytes, size);
  end_file(packer);
}

static void add_text(Packer *packer, const char *name, const char *text) {
  add_bytes(packer, name, text, (unsigned)str_len(text));
}

static HANDLE open_to_read(const wchar_t *path) {
  return CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                     0);
}

/* Copies everything from an open file. */
static void copy_blocks(Packer *packer, HANDLE source) {
  unsigned copied = 0;
  DWORD size = 0;
  while (!packer->has_failed && ReadFile(source, packer->block, BLOCK_SIZE, &size, 0) && size) {
    write_block(packer, packer->block, size);
    copied += size;
    packer->bytes_copied += size;
    site_app_progress.percent =
        (int)((unsigned long long)packer->bytes_copied * 100 / (packer->bytes_to_copy + 1));
  }
  if (copied != GetFileSize(source, 0)) {
    packer->has_failed = 1;
  }
}

static void add_file(Packer *packer, const char *name, const wchar_t *path) {
  if (packer->has_failed) {
    return;
  }
  HANDLE source = open_to_read(path);
  if (source == INVALID_HANDLE_VALUE) {
    DWORD error = GetLastError();
    ihu_log(L"[site app] %s cannot be read, error %u", path, error);
    fail(packer, error);
    return;
  }
  begin_file(packer, name);
  copy_blocks(packer, source);
  end_file(packer);
  CloseHandle(source);
}

/* ---- The whole package ---- */

/* Not the name of the browser's own program: whoever ends a program by its name must not hit
 * both. */
static void write_program_name(wchar_t name[PROGRAM_NAME_SIZE], unsigned id) {
  wsprintfW(name, L"site-%02x.exe", id);
}

static BYTE *write_manifest(const SiteApp *app, const wchar_t *program, unsigned *size) {
  wchar_t path[SITE_APP_PATH_SIZE];
  DWORD own_size = 0;
  unsigned length = 0;
  wide_path(path, host_program_dir(), MANIFEST_FILE, SITE_APP_PATH_SIZE);
  wchar_t *own = ihu_read_file(path, &own_size);
  if (!own) {
    return 0;
  }
  ManifestValues values = {.id = app->id, .program = program};
  wide_from_utf8(values.name, app->name, SITE_APP_NAME_SIZE);
  wchar_t *manifest = manifest_for_site_app(own, own_size / sizeof *own, &values, &length);
  ihu_free(own);
  *size = length * sizeof *manifest;
  return (BYTE *)manifest;
}

static unsigned size_of_file(const wchar_t *path) {
  HANDLE file = open_to_read(path);
  if (file == INVALID_HANDLE_VALUE) {
    return 0;
  }
  unsigned size = GetFileSize(file, 0);
  CloseHandle(file);
  return size;
}

static unsigned size_of_copied_files(const wchar_t *own_program) {
  unsigned size = size_of_file(own_program);
  for (unsigned i = 0; i < COUNT(COPIED_FILES); i++) {
    wchar_t path[SITE_APP_PATH_SIZE];
    wide_path(path, host_program_dir(), COPIED_FILES[i], SITE_APP_PATH_SIZE);
    size += size_of_file(path);
  }
  return size;
}

static void add_program(Packer *packer, const wchar_t *own_program, const wchar_t *new_name) {
  char name[PROGRAM_NAME_SIZE];
  int length = 0;
  for (; new_name[length]; length++) {
    name[length] = (char)new_name[length];
  }
  name[length] = 0;
  add_file(packer, name, own_program);
}

/* Everything but the manifest. */
static void add_contents(Packer *packer, const SiteApp *app, const wchar_t *own_program,
                         const wchar_t *program_name) {
  add_text(packer, ORIGIN_FILE, ORIGIN_TEXT);
  add_program(packer, own_program, program_name);
  for (unsigned i = 0; i < COUNT(COPIED_FILES); i++) {
    wchar_t path[SITE_APP_PATH_SIZE];
    wide_path(path, host_program_dir(), COPIED_FILES[i], SITE_APP_PATH_SIZE);
    add_file(packer, COPIED_FILES[i], path);
  }
  add_text(packer, SITE_APP_NAME_FILE, app->name);
  add_text(packer, SITE_APP_URL_FILE, app->url);
  /* A new site app speaks the language of the browser that makes it. */
  const char *language = language_code();
  if (*language) {
    add_text(packer, LANGUAGE_FILE, language);
  }
  for (unsigned i = 0; i < COUNT(PICTURES); i++) {
    int icon = PICTURES[i].icon;
    add_bytes(packer, PICTURES[i].name, app->icons[icon], app->icon_sizes[icon]);
  }
}

/* Fills the archive or the folder. */
static void add_everything(Packer *packer, const SiteApp *app) {
  wchar_t own_program[SITE_APP_PATH_SIZE];
  wchar_t program_name[PROGRAM_NAME_SIZE];
  unsigned manifest_size = 0;
  write_program_name(program_name, app->id);
  packer->file = INVALID_HANDLE_VALUE;
  packer->block = ihu_alloc(BLOCK_SIZE);
  BYTE *manifest = write_manifest(app, program_name, &manifest_size);
  if (!packer->block || !manifest || !GetModuleFileNameW(0, own_program, SITE_APP_PATH_SIZE)) {
    packer->has_failed = 1;
  } else {
    packer->bytes_to_copy = size_of_copied_files(own_program);
    if (packer->zip) {
      add_bytes(packer, MANIFEST_FILE, manifest, manifest_size);
      add_contents(packer, app, own_program, program_name);
    } else {
      /* The manifest comes last: without it the folder is no app yet. */
      add_contents(packer, app, own_program, program_name);
      add_bytes(packer, MANIFEST_FILE, manifest, manifest_size);
    }
  }
  ihu_free(manifest);
  ihu_free(packer->block);
}

static unsigned short today(void) {
  unsigned short now[8] = {2026, 1, 0, 1}; /* year, month, weekday, day... if there is no clock */
  net_utc_clock(now);
  return zip_date(now[0], now[1], now[3]);
}

int package_write(const SiteApp *app, const wchar_t *path) {
  ZipWriter *zip = ihu_alloc(sizeof *zip);
  if (!zip) {
    return 0;
  }
  Packer packer = {.zip = zip};
  if (zip_open(zip, path, today())) {
    add_everything(&packer, app);
  } else {
    fail(&packer, zip->error);
  }
  if (!zip_close(zip) && !packer.has_failed) {
    fail(&packer, zip->error);
  }
  if (packer.has_failed) {
    DeleteFileW(path);
  }
  ihu_log(L"[site app] package of %u files, %u bytes: %s", packer.files, zip->size,
          packer.has_failed ? L"failed" : L"ready");
  ihu_free(zip);
  return !packer.has_failed;
}

/* ---- Without the installer ---- */

static void delete_file(const wchar_t *folder, const char *name) {
  wchar_t path[SITE_APP_PATH_SIZE];
  wide_path(path, folder, name, SITE_APP_PATH_SIZE);
  DeleteFileW(path);
}

static void delete_folders(unsigned id) {
  BOOL (*remove_directory)(const wchar_t *path);
  *(void **)&remove_directory = coredll_function(L"RemoveDirectoryW");
  for (unsigned i = COUNT(FOLDERS); remove_directory && i > 0; i--) {
    wchar_t path[SITE_APP_PATH_SIZE];
    place_of_app(path, id, FOLDERS[i - 1]);
    remove_directory(path);
  }
}

/* Half an app is worse than none. Removes what package_write_to_folder has made, name by name. */
static void delete_everything(unsigned id, const wchar_t *folder) {
  static const char *const texts[] = {ORIGIN_FILE, SITE_APP_NAME_FILE, SITE_APP_URL_FILE,
                                      LANGUAGE_FILE, MANIFEST_FILE};
  wchar_t program_name[PROGRAM_NAME_SIZE];
  wchar_t program[SITE_APP_PATH_SIZE];
  for (unsigned i = 0; i < COUNT(COPIED_FILES); i++) {
    delete_file(folder, COPIED_FILES[i]);
  }
  for (unsigned i = 0; i < COUNT(PICTURES); i++) {
    delete_file(folder, PICTURES[i].name);
  }
  for (unsigned i = 0; i < COUNT(texts); i++) {
    delete_file(folder, texts[i]);
  }
  write_program_name(program_name, id);
  wsprintfW(program, L"%s%s", folder, program_name);
  DeleteFileW(program);
  delete_folders(id);
}

int package_write_to_folder(const SiteApp *app) {
  wchar_t path[SITE_APP_PATH_SIZE];
  place_of_app(path, app->id, L"");
  if (ihu_file_exists(path)) {
    return 0; /* the installer has left something there after all */
  }
  for (unsigned i = 0; i < COUNT(FOLDERS); i++) {
    place_of_app(path, app->id, FOLDERS[i]);
    CreateDirectoryW(path, 0);
  }
  place_of_app(path, app->id, L"\\app\\");
  Packer packer = {.folder = path};
  add_everything(&packer, app);
  ihu_log(L"[site app] %u files put into %s: %s", packer.files, path,
          packer.has_failed ? L"failed" : L"ready");
  if (packer.has_failed) {
    delete_everything(app->id, path);
  }
  return !packer.has_failed;
}
