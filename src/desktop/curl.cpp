// SPDX-License-Identifier: MIT
#include "desktop/curl.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

using std::string;

// A page must not read the files of this computer with an address like file:///etc/passwd.
const string CURL_PROGRAM = "curl --proto '=http,https'";

string shell_quote(const string &text) {
  string quoted = "'";
  for (char c : text) {
    if (c == '\'') {
      quoted += "'\\''"; // ends the quotation, adds a mark and begins another one
    } else {
      quoted += c;
    }
  }
  return quoted + "'";
}

string curl_header_options(const char *headers) {
  string options;
  const char *line = headers;
  while (const char *line_end = strstr(line, "\r\n")) {
    options += "-H " + shell_quote(string(line, line_end)) + " ";
    line = line_end + 2;
  }
  return options;
}

// A folder that only this run of the program uses.
static const string &temporary_folder() {
  static string folder;
  if (folder.empty()) {
    string name = (std::filesystem::temp_directory_path() / "supernova-XXXXXX").string();
    if (!mkdtemp(name.data())) {
      perror("cannot make a temporary folder");
      exit(1);
    }
    folder = name;
  }
  return folder;
}

static bool temporary_folder_used;

void curl_clean_up() {
  if (temporary_folder_used) {
    std::error_code ignored;
    std::filesystem::remove_all(temporary_folder(), ignored);
  }
}

static string read_all(const string &path) {
  std::ifstream file(path, std::ios::binary);
  return string(std::istreambuf_iterator<char>(file), {});
}

CurlAnswer curl_fetch(const string &method, const string &url, const char *user_agent,
                      const char *headers, const void *body, unsigned body_size) {
  temporary_folder_used = true;
  const string headers_file = temporary_folder() + "/headers";
  const string body_file = temporary_folder() + "/body";
  const string request_file = temporary_folder() + "/request";
  remove(headers_file.c_str());
  remove(body_file.c_str());

  string command = CURL_PROGRAM + " -sSL --suppress-connect-headers --max-time 20 --compressed";
  command += " -D " + shell_quote(headers_file) + " -o " + shell_quote(body_file);
  command += " -X " + shell_quote(method) + " -A " + shell_quote(user_agent) + " ";
  if (body) {
    std::ofstream(request_file, std::ios::binary).write((const char *)body, body_size);
    command += "--data-binary @" + shell_quote(request_file) + " ";
  }
  command += curl_header_options(headers);
  command += "-w '%{http_code}' -- " + shell_quote(url);

  CurlAnswer answer;
  FILE *output = popen(command.c_str(), "r");
  if (!output) {
    return answer;
  }
  char status[16] = "";
  if (fgets(status, sizeof status, output)) {
    answer.status = atoi(status);
  }
  pclose(output);
  answer.headers = read_all(headers_file);
  answer.body = read_all(body_file);
  fprintf(stderr, "fetch %s -> %d, %zu bytes\n", url.c_str(), answer.status, answer.body.size());
  return answer;
}
