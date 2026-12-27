# Tests. Everything here runs on this computer; docs/contributing/testing.md says what each part covers.

.PHONY: test test-runtime test-pages test-host test-media test-release

test: test-runtime test-pages test-host test-media test-release ## Run every automated test

test-release: ## The release history, in a temporary repository
	python3 -m unittest discover -s tests/build

test-runtime: desktop ## The engine and the runtime, through the desktop program
	node --test 'tests/runtime/*.test.mjs'

test-pages: ## Code of our own pages
	node --test 'tests/pages/*.test.mjs'

# The parts of the host that need no head unit, together with tests/host/fake_unit.c, which stands
# in for its drives and its clock. The sanitizers stop the tests at any read or write outside the
# memory that belongs to a text.
HOST_TESTED := \
  app/error_page app/files app/language app/services \
  http/cookie http/response http/url \
  site_apps/installed site_apps/launcher_icons site_apps/manifest site_apps/package site_apps/places \
  site_apps/site_app_name site_apps/zip_writer \
  system/memory_status \
  util/coredll util/wide_strings \
  video/stream_response
HOST_TESTS := $(wildcard tests/host/*.c)
HOST_TEST_CFLAGS := -std=gnu11 -g -O1 -Wall -Wextra -fshort-wchar -fsanitize=address,undefined \
  -fno-sanitize-recover=undefined -Itests/host -Isrc
HOST_TEST_HEADERS := $(shell find src/host src/abi src/platform tests/host -name '*.h')
UNIT_FOR_TESTS := build/tests/unit

test-host: build/tests/host ## Parts of the host that can run on this computer
	rm -rf $(UNIT_FOR_TESTS)
	mkdir -p $(UNIT_FOR_TESTS)
	build/tests/host $(UNIT_FOR_TESTS)
	python3 -m zipfile -t $(UNIT_FOR_TESTS)/HDD3/homebrew/Supernova/0x000000F0.zip

build/tests/host: $(HOST_TESTED:%=build/tests/obj/src/host/%.o) build/tests/obj/src/platform/pages.o $(HOST_TESTS:%.c=build/tests/obj/%.o)
	clang $(HOST_TEST_CFLAGS) -o $@ $^

build/tests/obj/%.o: %.c $(HOST_TEST_HEADERS)
	@mkdir -p $(@D)
	clang $(HOST_TEST_CFLAGS) -c $< -o $@

# These tests include the files that they test.
build/tests/obj/tests/host/cookies_test.o: src/host/http/cookies.c
build/tests/obj/tests/host/log_test.o: src/host/system/log.c

test-media: ## The media player, on a simulated host: no network, no waiting
	$(MAKE) TARGET=desktop build/desktop/tests/media-tests
	build/desktop/tests/media-tests
