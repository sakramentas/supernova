/* SPDX-License-Identifier: MIT
 *
 * An app looks after its picture in the unit's list of apps.
 */
#include "test.h"
#include "fake_unit.h"
#include "host/site_apps/launcher_icons.h"

#include <stdlib.h>

static const char IN_THE_APP[] = "\\HDD3\\Qt\\0x000000E3\\app\\icon.png";
static const char IN_THE_LIST[] = "\\SD\\Qt\\APPICON\\0x000000E3001.png";
static const char AS_AN_UPDATE[] = "\\SD\\Qt\\OTAICON\\0x000000E3001.png";

#define PNG(contents) "\x89PNG\r\n\x1a\n" contents "IEND\xae\x42\x60\x82"

static const char ICON[] = PNG("our own picture");
static const char OTHER_ICON[] = PNG("the unit's picture");

static void expect_file(const char *path, const char *expected) {
  unsigned size;
  char *contents = fake_unit_get(path, &size);
  expect_text(contents, expected);
  free(contents);
}

void test_launcher_icons(void) {
  test_case("without a list of apps nothing happens");
  fake_unit_put(IN_THE_APP, ICON, sizeof ICON - 1);
  launcher_icons_repair_own();
  expect(!fake_unit_has(IN_THE_LIST));

  test_case("a picture that is missing or cut off is written again");
  fake_unit_put(IN_THE_LIST, ICON, sizeof ICON - 9);
  fake_unit_put("\\SD\\Qt\\OTAICON\\.keep", "", 0);
  launcher_icons_repair_own();
  expect_file(IN_THE_LIST, ICON);
  expect_file(AS_AN_UPDATE, ICON);

  test_case("a picture that is whole stays, also if it is another one");
  fake_unit_put(IN_THE_LIST, OTHER_ICON, sizeof OTHER_ICON - 1);
  expect_int(launcher_icons_repair(0xE3, ICON, sizeof ICON - 1), 0);
  expect_file(IN_THE_LIST, OTHER_ICON);

  test_case("something that is no picture is never put there");
  fake_unit_put(IN_THE_LIST, "", 0);
  expect_int(launcher_icons_repair(0xE3, "text", 4), 0);
  expect_int(launcher_icons_repair(0xE3, 0, 0), 0);
  expect_file(IN_THE_LIST, "");
}
