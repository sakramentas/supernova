/* SPDX-License-Identifier: MIT */
#include "test.h"
#include "host/util/calendar.h"
#include "host/util/queue.h"
#include "host/util/string_builder.h"
#include "host/util/wide_strings.h"

static const long long LARGEST = 0x7FFFFFFFFFFFFFFFLL;

static const char *formatted(long long value) {
  static char text[INT64_DIGITS + 1];
  text[format_int64(text, value)] = 0;
  return text;
}

static void test_numbers(void) {
  test_case("a number ends where its digits end");
  expect_int(parse_int64("120abc"), 120);
  expect_int(parse_int64("abc"), 0);
  expect_int(parse_int64(""), 0);

  test_case("a number that is too large becomes the largest one");
  expect_int(parse_int64("99999999999999999999999"), LARGEST);
  expect_int(parse_int("99999999999"), 0x7FFFFFFF);

  test_case("numbers are written as they are read");
  expect_text(formatted(0), "0");
  expect_text(formatted(-15), "-15");
  expect_text(formatted(LARGEST), "9223372036854775807");
  expect_text(formatted(-LARGEST - 1), "-9223372036854775808");

  test_case("hexadecimal digits may be capital or small letters");
  expect_int(hex_digit('7'), 7);
  expect_int(hex_digit('b'), 11);
  expect_int(hex_digit('F'), 15);
  expect_int(hex_digit('g'), -1);
}

static void test_comparisons(void) {
  test_case("texts are equal only as a whole");
  expect(str_eq("abc", "abc"));
  expect(!str_eq("abc", "abcd"));
  expect(!str_eq("abc", "ABC"));

  test_case("a prefix may be compared without regard to capitals");
  expect(str_starts_with("https://a", "https://"));
  expect(!str_starts_with("http", "https://"));
  expect(str_starts_with_any_case("HttpOnly", "httponly"));
}

static void test_header_value(void) {
  static const char head[] = "HTTP/1.1 200 OK\r\nContent-Type-Extra: no\r\ncontent-type:  a/b\r\n"
                             "Empty:\r\n";
  test_case("a field of a head is found by its whole name");
  expect(str_starts_with(header_value(head, "content-type"), "a/b\r\n"));
  expect(str_starts_with(header_value(head, "empty"), "\r\n"));
  expect(!header_value(head, "content"));
  expect(!header_value(head, "http/1.1 200 ok"));
}

static void test_string_builder(void) {
  char buffer[8];
  test_case("a text that does not fit is cut and keeps its zero byte");
  StringBuilder text = string_builder(buffer, sizeof buffer);
  append(&text, "ab");
  append_int(&text, -12);
  append_char(&text, '/');
  expect_text(buffer, "ab-12/");
  append(&text, "xyz");
  expect_text(buffer, "ab-12/x");
  expect_int(text.length, 7);
}

static void test_wide_strings(void) {
  static const wchar_t expected[] = L"A\u00e9\u20ac?";
  wchar_t wide[12];
  test_case("UTF-8 becomes UTF-16, and characters beyond 16 bits a question mark");
  expect_int(wide_from_utf8(wide, "A\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80\nB", 12), 4);
  expect(!memcmp(wide, expected, sizeof expected));

  test_case("UTF-8 that ends in the middle of a character is not read beyond its end");
  expect_int(wide_from_utf8(wide, "A\xe2\x82", 12), 2);

  test_case("a long name is cut to the size of the buffer");
  expect_int(wide_from_utf8(wide, "0123456789abcdef", 12), 11);

  test_case("a path gets backslashes");
  static const wchar_t path[] = L"\\x\\qml\\m";
  wide_path(wide, L"\\x\\", "qml/m", 12);
  expect(!memcmp(wide, path, sizeof path));
}

static void test_queue(void) {
  static Queue queue;
  static int items[QUEUE_CAPACITY + 1];
  test_case("a queue gives back what it took in the same order, and nothing when it is empty");
  for (int round = 0; round < 3; round++) {
    expect(!queue_pop(&queue));
    for (int i = 0; i < QUEUE_CAPACITY; i++) {
      expect(queue_push(&queue, &items[i]));
    }
    expect(!queue_push(&queue, &items[QUEUE_CAPACITY]));
    for (int i = 0; i < QUEUE_CAPACITY; i++) {
      expect(queue_pop(&queue) == &items[i]);
    }
  }
}

static void test_calendar(void) {
  test_case("days are counted from 1 January 1970, with leap years");
  expect_int(calendar_days_since_1970(1970, 1, 1), 0);
  expect_int(calendar_days_since_1970(1969, 12, 31), -1);
  expect_int(calendar_days_since_1970(2000, 3, 1), 11017);
  expect_int(calendar_days_since_1970(2024, 2, 29), 19782);
  expect_int(calendar_days_since_1970(2100, 3, 1) - calendar_days_since_1970(2100, 2, 28), 1);
}

void test_strings(void) {
  test_numbers();
  test_comparisons();
  test_header_value();
  test_string_builder();
  test_wide_strings();
  test_queue();
  test_calendar();
}
