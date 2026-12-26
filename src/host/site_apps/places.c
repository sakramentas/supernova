/* SPDX-License-Identifier: MIT */
#include "host/site_apps/places.h"
#include "host/host.h"

enum { ROOT_SIZE = 200, DRIVE_SIZE = 60 };

/* The folder with all apps, such as "\HDD3\Qt\": what comes before "0x..." in our own path. */
static const wchar_t *apps_folder(void) {
  static wchar_t root[ROOT_SIZE];
  if (root[0]) {
    return root;
  }
  const wchar_t *own = host_program_dir();
  int length = 0;
  while (own[length] &&
         !(own[length] == L'\\' && own[length + 1] == L'0' && own[length + 2] == L'x')) {
    length++;
  }
  for (int i = 0; i <= length && i < ROOT_SIZE - 1; i++) {
    root[i] = own[i];
  }
  return root;
}

void place_of_app(wchar_t *path, unsigned id, const wchar_t *rest) {
  wsprintfW(path, L"%s0x%08X%s", apps_folder(), id, rest);
}

/* The package has to be on the same drive as the apps. */
void place_of_package(wchar_t *path, unsigned id) {
  const wchar_t *root = apps_folder();
  wchar_t drive[DRIVE_SIZE];
  int length = 1; /* the first character is a backslash */
  while (root[length] && root[length] != L'\\' && length < DRIVE_SIZE - 1) {
    length++;
  }
  memcpy(drive, root, (size_t)length * sizeof *drive);
  drive[length] = 0;
  wsprintfW(path, L"%s\\homebrew", drive);
  CreateDirectoryW(path, 0);
  wsprintfW(path, L"%s\\homebrew\\Supernova", drive);
  CreateDirectoryW(path, 0);
  wsprintfW(path, L"%s\\homebrew\\Supernova\\0x%08X.zip", drive, id);
}

void place_of_unpacking(wchar_t *path, unsigned id) {
  wsprintfW(path, L"\\HDD7\\Qt\\0x%08X", id);
}

void place_of_launcher_icon(wchar_t *path, unsigned id, int which) {
  wsprintfW(path, L"\\SD\\Qt\\%s\\0x%08X001.png", which ? L"OTAICON" : L"APPICON", id);
}
