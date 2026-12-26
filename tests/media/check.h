// SPDX-License-Identifier: MIT
//
// The little that these tests need of a test framework. A failed check is written down and the
// test goes on.
#pragma once

#include <iostream>
#include <string>

extern int checks_done;
extern int checks_failed;

inline bool report_check(bool good, const char *file, int line) {
  checks_done++;
  if (!good) {
    checks_failed++;
    std::cout << file << ":" << line << ": ";
  }
  return good;
}

template <typename Actual, typename Expected>
void check_equal(const Actual &actual, const Expected &expected, const char *text, const char *file,
                 int line) {
  if (!report_check(actual == expected, file, line)) {
    std::cout << text << " is \"" << actual << "\", not \"" << expected << "\"\n";
  }
}

inline void check_between(double actual, double least, double most, const char *text,
                          const char *file, int line) {
  if (!report_check(actual >= least && actual <= most, file, line)) {
    std::cout << text << " is " << actual << ", not between " << least << " and " << most << "\n";
  }
}

inline void check_true(bool condition, const char *text, const char *file, int line) {
  if (!report_check(condition, file, line)) {
    std::cout << "not true: " << text << "\n";
  }
}

#define CHECK(condition) check_true(condition, #condition, __FILE__, __LINE__)
#define CHECK_EQUAL(actual, expected) check_equal(actual, expected, #actual, __FILE__, __LINE__)
#define CHECK_BETWEEN(actual, least, most)                                                         \
  check_between(actual, least, most, #actual, __FILE__, __LINE__)
