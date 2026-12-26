/* SPDX-License-Identifier: MIT */
#include "test.h"
#include "host/app/files.h"
#include "host/app/language.h"
#include "host/util/strings.h"

static void choose(const char *code) {
  files_write(LANGUAGE_FILE, code, (unsigned)str_len(code));
  language_load();
}

void test_language(void) {
  test_case("sites are asked for English when nobody has chosen a language");
  expect_text(language_accept_value(), "en-US,en;q=0.9");
  language_load();
  expect_text(language_accept_value(), "en-US,en;q=0.9");
  expect_text(language_code(), "");

  test_case("sites are asked for the chosen language, then without its region, then for English");
  choose("pt-BR");
  expect_text(language_accept_value(), "pt-BR,pt;q=0.9,en;q=0.8");
  expect_text(language_code(), "pt-BR");
  choose("de");
  expect_text(language_accept_value(), "de,en;q=0.8");

  test_case("English is not asked for twice");
  choose("en-GB");
  expect_text(language_accept_value(), "en-GB,en;q=0.9");
  choose("en");
  expect_text(language_accept_value(), "en");

  test_case("nothing but a code gets into the requests");
  choose("de\r\nX-Header: 1");
  expect_text(language_accept_value(), "en-US,en;q=0.9");
  choose("de-abcdefghijklmnop");
  expect_text(language_code(), "");
  choose("-de");
  expect_text(language_code(), "");
  choose("");
  expect_text(language_code(), "");
}
