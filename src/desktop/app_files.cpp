// SPDX-License-Identifier: MIT
#include "desktop/app_files.h"

#include <cstdio>
#include <filesystem>

using std::string;

static const Settings *settings;

void app_files_start(const Settings &the_settings) {
  settings = &the_settings;
}

static bool read_file(const string &path, string *content) {
  FILE *file = fopen(path.c_str(), "rb");
  if (!file) {
    return false;
  }
  content->clear();
  char buffer[65536];
  size_t count;
  while ((count = fread(buffer, 1, sizeof buffer, file)) > 0) {
    content->append(buffer, count);
  }
  bool good = !ferror(file); // a folder can be opened, but not read
  fclose(file);
  return good;
}

bool app_file_read(const string &name, string *content) {
  // An installed app of one site finds its name and address in these two files.
  if (!settings->site_url.empty() && name == "name.txt") {
    *content = settings->site_name;
    return true;
  }
  if (!settings->site_url.empty() && name == "site.txt") {
    *content = settings->site_url;
    return true;
  }
  return read_file(settings->data_folder + "/" + name, content) ||
         read_file(settings->stage_folder + "/" + name, content);
}

bool app_file_write(const string &name, const void *data, size_t size) {
  std::filesystem::path path = std::filesystem::path(settings->data_folder) / name;
  std::error_code ignored; // fopen() finds out
  std::filesystem::create_directories(path.parent_path(), ignored);
  FILE *file = fopen(path.c_str(), "wb");
  if (!file) {
    fprintf(stderr, "cannot write %s\n", path.c_str());
    return false;
  }
  bool good = fwrite(data, 1, size, file) == size;
  return fclose(file) == 0 && good;
}

string app_file_of_url(const string &url) {
  if (url.compare(0, 6, "app://") != 0) {
    return "";
  }
  size_t path = url.find('/', 6);
  if (path == string::npos) {
    return "";
  }
  size_t path_end = url.find_first_of("?#", path);
  if (path_end == string::npos) {
    path_end = url.size();
  }
  return "web/" + url.substr(path + 1, path_end - path - 1);
}
