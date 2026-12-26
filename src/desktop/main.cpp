// SPDX-License-Identifier: MIT
//
// The desktop program: opens a page in the engine of the head unit on this computer, does what a
// script of steps says, and tells what came of it.
// docs/contributing/desktop-program.md has examples.
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <unistd.h>

#include "desktop/curl.h"
#include "desktop/desktop_host.h"
#include "desktop/script_steps.h"
#include "desktop/settings.h"
#include "engine/css_compat.h"

using std::string;

enum { EXIT_GOOD = 0, EXIT_FAILED = 1, EXIT_USAGE = 2 };

static void print_help() {
  printf("Usage: supernova [OPTION...] STAGE ADDRESS [STEP...]\n"
         "       supernova --css FILE\n"
         "\n"
         "Opens a page as the head unit does and carries out the steps, one after the other.\n"
         "STAGE is the folder that `make stage` fills, build/stage. ADDRESS is a web address,\n"
         "or app://local/PATH for a file of STAGE/web. Messages of the engine, of the page's\n"
         "console and of the player go to the standard error output.\n"
         "\n"
         "Steps. The screen is 748 x 856 pixels, 0,0 is at the top left:\n");
  print_steps_help();
  printf("\nOptions:\n");
  print_options_help();
  printf("  --css FILE\n"
         "      only translates a style sheet into the CSS that the engine understands\n"
         "\n"
         "Example:\n"
         "  supernova build/stage app://local/demos/sample.mp4 wait:2000 video shot:a.png\n");
}

// Translates a style sheet and prints the result, as tests/runtime/css.test.mjs needs it.
static int translate_css(const char *path) {
  FILE *file = fopen(path, "rb");
  if (!file) {
    perror(path);
    return EXIT_FAILED;
  }
  string css;
  char buffer[65536];
  size_t count;
  while ((count = fread(buffer, 1, sizeof buffer, file)) > 0) {
    css.append(buffer, count);
  }
  fclose(file);

  auto start = std::chrono::steady_clock::now();
  string translated = modern(css.data(), css.size());
  std::chrono::duration<double, std::milli> ms = std::chrono::steady_clock::now() - start;
  fprintf(stderr, "%zu -> %zu, %.1f ms\n", css.size(), translated.size(), ms.count());
  fwrite(translated.data(), 1, translated.size(), stdout);
  return EXIT_GOOD;
}

// "build/stage" gives "build/desktop-data": the data must survive when the stage is made anew.
static string default_data_folder(const string &stage_folder) {
  std::filesystem::path stage = std::filesystem::absolute(stage_folder).lexically_normal();
  if (!stage.has_filename()) { // it ended with a slash
    stage = stage.parent_path();
  }
  return (stage.parent_path() / "desktop-data").string();
}

static int run_script(const Settings &settings, const char *address, char **steps, int count) {
  for (int i = 0; i < count; i++) {
    if (!check_step(steps[i])) {
      return EXIT_USAGE;
    }
  }
  if (!desktop_host_start(settings)) {
    return EXIT_FAILED;
  }
  desktop_host_open(address);
  bool good = true;
  for (int i = 0; i < count; i++) {
    good &= run_step(steps[i]);
  }
  curl_clean_up();
  return good ? EXIT_GOOD : EXIT_FAILED;
}

int main(int argc, char **argv) {
  if (argc > 1 && (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)) {
    print_help();
    return EXIT_GOOD;
  }
  if (argc == 3 && strcmp(argv[1], "--css") == 0) {
    return translate_css(argv[2]);
  }
  Settings settings;
  int first = read_options(argc, argv, &settings);
  if (first < 0) {
    return EXIT_USAGE;
  }
  if (argc - first < 2) {
    fprintf(stderr, "Usage: supernova [OPTION...] STAGE ADDRESS [STEP...]\n"
                    "supernova --help explains everything.\n");
    return EXIT_USAGE;
  }
  settings.stage_folder = argv[first];
  if (settings.data_folder.empty()) {
    settings.data_folder = default_data_folder(settings.stage_folder);
  }
  int result = run_script(settings, argv[first + 1], argv + first + 2, argc - first - 2);
  fflush(stdout);
  _exit(result); // the threads of the player are still at work
}
