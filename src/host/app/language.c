/* SPDX-License-Identifier: MIT */
#include "host/app/language.h"
#include "host/app/files.h"
#include "host/util/string_builder.h"

/* What sites are asked for when nobody has chosen a language. */
#define DEFAULT_ACCEPT_LANGUAGE "en-US,en;q=0.9"

enum { LONGEST_CODE = 16 };

typedef struct Language {
  char code[LONGEST_CODE + 1];
  char accept_value[64];
} Language;

/* Other threads may read one of them while the other one is being written. */
static Language languages[2] = {{.accept_value = DEFAULT_ACCEPT_LANGUAGE}};
static volatile int current;

/* The code goes into every request, so it must not have anything else in it. */
static int is_code(const char *text, unsigned size) {
  if (!size || size > LONGEST_CODE || !is_letter(text[0])) {
    return 0;
  }
  for (unsigned i = 0; i < size; i++) {
    if (!is_letter(text[i]) && text[i] != '-') {
      return 0;
    }
  }
  return 1;
}

/* First the language with its region, then the language alone, then English. */
static void write_accept_value(Language *language) {
  const char *code = language->code;
  unsigned base = 0; /* the length of "pt" in "pt-BR" */
  while (code[base] && code[base] != '-') {
    base++;
  }
  int is_english = base == 2 && str_starts_with_any_case(code, "en");
  StringBuilder value = string_builder(language->accept_value, sizeof language->accept_value);
  append(&value, code);
  if (code[base]) {
    append(&value, ",");
    append_bytes(&value, code, base);
    append(&value, ";q=0.9");
  }
  if (!is_english) {
    append(&value, ",en;q=0.8");
  }
}

void language_load(void) {
  int next = !current;
  Language *language = &languages[next];
  unsigned size = 0;
  char *text = files_read(LANGUAGE_FILE, &size);
  memset(language, 0, sizeof *language);
  if (text && is_code(text, size)) {
    memcpy(language->code, text, size);
    write_accept_value(language);
  } else {
    memcpy(language->accept_value, DEFAULT_ACCEPT_LANGUAGE, sizeof DEFAULT_ACCEPT_LANGUAGE);
  }
  ihu_free(text);
  __atomic_store_n(&current, next, __ATOMIC_RELEASE);
}

const char *language_code(void) {
  return languages[__atomic_load_n(&current, __ATOMIC_ACQUIRE)].code;
}

const char *language_accept_value(void) {
  return languages[__atomic_load_n(&current, __ATOMIC_ACQUIRE)].accept_value;
}
