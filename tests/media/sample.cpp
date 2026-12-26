// SPDX-License-Identifier: MIT
#include "sample.h"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>

static std::string read_sample() {
  const char *path = "src/pages/demos/sample.mp4";
  std::ifstream file(path, std::ios::binary);
  std::string content((std::istreambuf_iterator<char>(file)), {});
  if (content.empty()) {
    std::cerr << "cannot read " << path << "; run the tests in the main folder\n";
    exit(EXIT_FAILURE);
  }
  return content;
}

const std::string &sample_video() {
  static const std::string content = read_sample();
  return content;
}
