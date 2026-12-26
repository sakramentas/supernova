# Supernova Browser
#
#   make setup      download the pinned toolchain and libraries into deps/
#   make            the desktop engine, for quick work on this computer
#   make device     the program for the head unit
#   make package    the installable package, build/supernova.zip
#   make test       every automated test that runs on this computer
#   make help       all targets
#
# The build runs in one of two targets: `desktop` (this computer) and `device` (the
# head unit's ARM processor). TARGET selects it; the public targets below set it for you.

TARGET ?= desktop
BUILD  ?= build/$(TARGET)

.DEFAULT_GOAL := desktop
.DELETE_ON_ERROR:

include mk/toolchain.mk
include mk/engine.mk
include mk/media.mk
include mk/runtime.mk
include mk/host.mk
include mk/package.mk
include mk/test.mk
include mk/quality.mk

.PHONY: setup desktop memcheck device clean help

setup: ## Download the pinned toolchain and libraries into deps/
	tools/build/fetch-deps.sh

desktop: ## Build the engine for this computer, with its files in build/stage/
	$(MAKE) TARGET=desktop build/desktop/supernova stage

memcheck: ## Build build/asan/supernova, which stops at mistakes with memory
	$(MAKE) TARGET=desktop ASAN=1 BUILD=build/asan build/asan/supernova
	$(MAKE) stage

device: ## Build the program for the head unit, build/device/web.exe
	rm -f build/device/web.exe
	$(MAKE) TARGET=device build/device/web.exe build/runtime.bin

clean: ## Remove our own build products; the libraries stay built
	rm -rf build/stage build/runtime.* build/entities.bin build/*/engine build/*/media build/*/desktop build/*/platform build/*/host build/*/supernova build/*/*.elf build/*/*.exe

help: ## Show this list
	@grep -hE '^[a-z][a-z-]*:.*## ' $(MAKEFILE_LIST) | sed -E 's/^([a-z-]+):.*## /\1\t/' | sort | awk -F'\t' '{ printf "  %-14s %s\n", $$1, $$2 }'
