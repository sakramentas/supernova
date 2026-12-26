# The JavaScript side: bundled by esbuild, then compiled to QuickJS bytecode, because every
# page starts it anew.

RUNTIME_SRC := $(shell find src/runtime -name node_modules -prune -o -name '*.js' -print -o -name '*.mjs' -print) \
               src/host/version.h

build/runtime.js build/entities.bin &: $(RUNTIME_SRC)
	@mkdir -p build
	node src/runtime/build.mjs build/runtime.js build/entities.bin

build/desktop/compile-bytecode: tools/build/compile-bytecode.c
	$(MAKE) TARGET=desktop $(patsubst %,build/desktop/quickjs/%.o,quickjs libregexp libunicode dtoa)
	clang -O1 -I$(QUICKJS) -o $@ $< $(patsubst %,build/desktop/quickjs/%.o,quickjs libregexp libunicode dtoa) -lm -lpthread

build/runtime.bin: build/runtime.js build/desktop/compile-bytecode
	build/desktop/compile-bytecode $< $@

# The files that the program finds next to it, as in the installed package.
.PHONY: stage
stage: build/runtime.bin build/entities.bin ## Collect fonts, pages and the runtime in build/stage/
	@mkdir -p build/stage
	@cp build/runtime.bin build/entities.bin assets/fonts/*.ttf build/stage/
	@node src/pages/build.mjs build/stage/web
