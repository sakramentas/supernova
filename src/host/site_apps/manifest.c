/* SPDX-License-Identifier: MIT */
#include "host/site_apps/manifest.h"

enum { BYTE_ORDER_MARK = 0xFEFF, MAX_LINES = 400, VALUE_SIZE = 90 };

typedef enum { PACKAGE_ID, PART_NUMBER, PROGRAM, NAME } ValueKind;

/* A manifest has sections for many languages, so ApplicationName comes about forty times. */
static const struct {
  const wchar_t *key;
  ValueKind kind;
} REPLACED[] = {
    {L"PackageID", PACKAGE_ID},        {L"PartNumber", PART_NUMBER}, {L"ViewProcessName", PROGRAM},
    {L"ApplicationName", NAME},        {L"LegacyName", NAME},        {L"ApplicationNameTTS", NAME},
    {L"ProjectApplicationName", NAME},
};

static void write_value(wchar_t *to, ValueKind kind, const ManifestValues *values) {
  switch (kind) {
  case PACKAGE_ID:
    wsprintfW(to, L"0x%08X", values->id);
    break;
  case PART_NUMBER: /* eight digits and two letters; no other app may have the same */
    wsprintfW(to, L"\"99000%03uAA\"", values->id);
    break;
  case PROGRAM:
    wsprintfW(to, L"\"%s\"", values->program);
    break;
  case NAME:
    wsprintfW(to, L"\"%s\"", values->name);
    break;
  }
}

/* The length of the key in a line "Key = value", or 0. */
static unsigned key_length(const wchar_t *line, unsigned length) {
  for (unsigned i = 1; i + 2 < length; i++) {
    if (line[i] == L' ' && line[i + 1] == L'=' && line[i + 2] == L' ') {
      return i;
    }
  }
  return 0;
}

/* Writes the new value of the line, if it has one of the keys. */
static int find_new_value(const wchar_t *line, unsigned length, const ManifestValues *values,
                          wchar_t new_value[VALUE_SIZE]) {
  for (unsigned i = 0; i < sizeof REPLACED / sizeof *REPLACED; i++) {
    const wchar_t *key = REPLACED[i].key;
    if (ihu_wcslen(key) == length && !memcmp(line, key, length * sizeof *line)) {
      write_value(new_value, REPLACED[i].kind, values);
      return 1;
    }
  }
  return 0;
}

/* Copies one line with its new value, if it gets one. Returns the length of what was written. */
static unsigned copy_line(wchar_t *to, const wchar_t *line, unsigned length,
                          const ManifestValues *values) {
  wchar_t new_value[VALUE_SIZE];
  unsigned key = key_length(line, length);
  if (!key || !find_new_value(line, key, values, new_value)) {
    memcpy(to, line, length * sizeof *line);
    return length;
  }
  unsigned kept = key + 3; /* with " = " */
  unsigned value_length = (unsigned)ihu_wcslen(new_value);
  memcpy(to, line, kept * sizeof *line);
  memcpy(to + kept, new_value, value_length * sizeof *new_value);
  return kept + value_length;
}

wchar_t *manifest_for_site_app(const wchar_t *own, unsigned length, const ManifestValues *values,
                               unsigned *new_length) {
  if (!length || own[0] != BYTE_ORDER_MARK) {
    return 0;
  }
  wchar_t *text = ihu_alloc((length + MAX_LINES * VALUE_SIZE) * sizeof *text);
  if (!text) {
    return 0;
  }
  unsigned written = 0;
  unsigned at = 0;
  for (int line = 0; at < length && line < MAX_LINES; line++) {
    unsigned end = at;
    while (end < length && own[end] != L'\n') {
      end++;
    }
    written += copy_line(text + written, own + at, end - at, values);
    if (end < length) {
      text[written++] = L'\n';
    }
    at = end + 1;
  }
  *new_length = written;
  return text;
}
