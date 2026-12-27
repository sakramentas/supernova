/* SPDX-License-Identifier: MIT */
#include "host/site_apps/launcher_icons.h"

#include "host/host.h"
#include "host/site_apps/places.h"

static const unsigned char PNG_BEGIN[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
static const unsigned char PNG_END[8] = {'I', 'E', 'N', 'D', 0xae, 0x42, 0x60, 0x82};

static int is_whole_png(const unsigned char *data, unsigned size) {
  return data && size > sizeof PNG_BEGIN + sizeof PNG_END &&
         !memcmp(data, PNG_BEGIN, sizeof PNG_BEGIN) &&
         !memcmp(data + size - sizeof PNG_END, PNG_END, sizeof PNG_END);
}

static int is_whole_file(const wchar_t *path) {
  DWORD size = 0;
  void *data = ihu_read_file(path, &size);
  int is_whole = is_whole_png(data, size);
  ihu_free(data);
  return is_whole;
}

static int write_icon(const wchar_t *path, const void *png, unsigned size) {
  DWORD written = 0;
  HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (file == INVALID_HANDLE_VALUE) {
    ihu_log(L"[icon] %s: error %u", path, GetLastError());
    return 0;
  }
  WriteFile(file, png, size, &written, 0);
  FlushFileBuffers(file); /* the car may be switched off in a moment */
  CloseHandle(file);
  ihu_log(L"[icon] %s was not there: %u of %u bytes written", path, written, size);
  return written == size;
}

int launcher_icons_repair(unsigned id, const void *png, unsigned size) {
  if (!is_whole_png(png, size)) {
    return 0;
  }
  int repaired = 0;
  for (int i = 0; i < LAUNCHER_ICONS; i++) {
    wchar_t path[SITE_APP_PATH_SIZE];
    place_of_launcher_icon(path, id, i);
    repaired += !is_whole_file(path) && write_icon(path, png, size);
  }
  return repaired;
}

void launcher_icons_repair_own(void) {
  wchar_t path[SITE_APP_PATH_SIZE];
  DWORD size = 0;
  place_of_app(path, host_package_id(), L"\\app\\icon.png");
  void *png = ihu_read_file(path, &size);
  launcher_icons_repair(host_package_id(), png, size);
  ihu_free(png);
}
