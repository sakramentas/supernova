// SPDX-License-Identifier: MIT
//
// The network of the desktop program is the command line program curl. That is slow, but simple,
// and it understands every proxy and certificate that this computer is set up for.
#pragma once

#include <string>

// The beginning of every command line: the program with the options that keep a page harmless.
extern const std::string CURL_PROGRAM;

// Puts quotation marks around a text so that the shell takes it as one word, whatever a web page
// has put into it.
std::string shell_quote(const std::string &text);

// Options of curl for header lines that end with \r\n each.
std::string curl_header_options(const char *headers);

struct CurlAnswer {
  int status = 0; // 0: no answer
  std::string headers;
  std::string body;
};

// Sends a request and waits for the whole answer. Follows redirections. user_agent: one of
// abi/user_agent.h; body: may be 0.
CurlAnswer curl_fetch(const std::string &method, const std::string &url, const char *user_agent,
                      const char *headers, const void *body, unsigned body_size);

// Deletes the temporary files of curl_fetch(). To be called at the end of the program.
void curl_clean_up();
