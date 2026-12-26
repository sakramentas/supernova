# How the code looks and what catches mistakes early. docs/contributing/code-style.md has the rest.

CLANG_FORMAT ?= clang-format
RUFF ?= deps/venv/bin/ruff
SHELL_SCRIPTS := $(shell find tools -name '*.sh')

# Not ours, or made by a tool
C_FILES := $(filter-out src/host/net/roots.c,$(shell find src tests tools \
	-name node_modules -prune -o \( -name '*.c' -o -name '*.cpp' -o -name '*.h' \) -print))

.PHONY: format format-check lint

format: ## Format all code
	$(CLANG_FORMAT) -i $(C_FILES)
	$(RUFF) format -q tools
	npx --no-install prettier --write --log-level warn .

format-check: ## Tell which files are not formatted
	$(CLANG_FORMAT) --dry-run --Werror $(C_FILES)
	$(RUFF) format -q --check tools
	npx --no-install prettier --check --log-level warn .

lint: ## Look for common mistakes
	$(RUFF) check -q tools
	npx --no-install eslint .
	@for script in $(SHELL_SCRIPTS); do sh -n $$script || exit 1; done
	python3 tools/build/check-docs.py
