/* SPDX-License-Identifier: MIT
 *
 * Dates of the Gregorian calendar as numbers.
 */
#pragma once

/* The days from 1 January 1970 to a date. month and day count from 1. The year is thought to begin
 * in March, so that the leap day is its last one; an era is the 400 years after which the calendar
 * repeats itself. */
static inline long long calendar_days_since_1970(int year, int month, int day) {
  int march_year = month < 3 ? year - 1 : year;
  int march_month = month < 3 ? month + 9 : month - 3;
  int era = march_year / 400;
  int year_of_era = march_year - era * 400;
  int day_of_year = (153 * march_month + 2) / 5 + day - 1;
  int day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
  return (long long)era * 146097 + day_of_era - 719468;
}

static inline long long calendar_ms_since_1970(int year, int month, int day, long long seconds) {
  return (calendar_days_since_1970(year, month, day) * 86400 + seconds) * 1000;
}
