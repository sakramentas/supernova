# Compilers and flags for the two targets.

DEPS ?= deps
ZIG  ?= $(DEPS)/zig/ziglang/zig

QUICKJS  := $(DEPS)/quickjs-ng/quickjs
LITEHTML := $(DEPS)/litehtml/litehtml
PLUTOVG  := $(DEPS)/sammycage/plutovg

comma := ,

ifeq ($(TARGET),device)
# The engine for the head unit is an ordinary static "Linux" ARM program (see
# docs/architecture/linux-on-ce.md). musl and libc++ come with zig and are built for the same
# processor. No NEON and only 16 double registers: that is what the unit's own programs use.
# Without softfp every floating point operation would be a call. The thread pointer is read
# through a function; src/platform/syscalls.c holds the variable.
ARCH     := -target arm-linux-musleabi -mcpu=cortex_a9-neon-d32+strict_align -mfloat-abi=softfp -fno-math-errno
CC       := $(ZIG) cc $(ARCH)
CXX      := $(ZIG) c++ $(ARCH)
OPTFLAGS := -O2 -g0 -s -fno-sanitize=all -ffunction-sections -fdata-sections -mtp=soft
else
CC       := clang
CXX      := clang++
# ASAN=1 builds with the address and undefined behaviour sanitizers: `make memcheck`.
OPTFLAGS := $(if $(ASAN),-O1 -g -fsanitize=address$(comma)undefined -fno-sanitize=function$(comma)vptr -fno-omit-frame-pointer,-O2 -g)
endif

INCLUDES := -Isrc -I$(QUICKJS) -I$(LITEHTML)/include -I$(LITEHTML)/include/litehtml -I$(LITEHTML)/src \
            -I$(LITEHTML)/src/gumbo/src -I$(LITEHTML)/containers/cairo -I$(PLUTOVG)/include -I$(PLUTOVG)/source
DEFINES  := -D_GNU_SOURCE -DPLUTOVG_BUILD -DPLUTOVG_BUILD_STATIC -DNDEBUG -DLITEHTML_NO_THREADS
WARNINGS := -Wall -Wno-unused-function
