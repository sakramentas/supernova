#!/bin/sh
# SPDX-License-Identifier: MIT
#
# Brings everything that the build needs into deps/ and node_modules/, in fixed versions. What is
# there already stays, so it can be run again after an interruption.
#
# Needs Linux on x86-64 with git, curl, patch, make, node, python3 with venv, and clang, lld and
# llvm (18 and newer).
set -eu

cd "$(dirname "$0")/../.."
root=$PWD
mkdir -p deps

ZIG=0.14.1
ZIG_SHA256=6eb9d4d759b292c83810dbee2e9e8e3fbfbf01d864e6e9811bae711fd74e1c2f
FFMPEG=n7.1.1
FFMPEG_SHA256=f117507dc501f2a6c11f9241d8d0c3213846cfad91764361af37befd6b6c523d

# clone OWNER/NAME COMMIT: only that commit, into deps/OWNER/NAME
clone() {
  [ -f "deps/$1/.git/complete" ] && return
  rm -rf "deps/$1"
  git init -q "deps/$1"
  git -C "deps/$1" fetch -q --depth 1 "https://github.com/$1" "$2"
  git -C "deps/$1" checkout -q FETCH_HEAD
  touch "deps/$1/.git/complete"
}

# check SHA256 FILE
check() {
  echo "$1  $2" | sha256sum -c --quiet
}

echo "Libraries"
clone quickjs-ng/quickjs f7a7f0748a4a9fa05e6efc3a2c9e5c6eaefaba7a
clone webmproject/libwebp 4fa21912338357f89e4fd51cf2368325b59e9bd9
clone sammycage/plutovg e37550c3e921957a62b369d9315897c5695ab050
clone litehtml/litehtml db025887874b99c1d39570341af9e3308285c3e3
if git -C deps/litehtml/litehtml diff --quiet; then
  git -C deps/litehtml/litehtml apply "$root/third_party/patches/litehtml.patch"
fi

# Also works on a checkout that already has the 0.7 layout patches.
if ! git -C deps/litehtml/litehtml apply --reverse --check "$root/third_party/patches/layers.patch" 2>/dev/null; then
  git -C deps/litehtml/litehtml apply "$root/third_party/patches/layers.patch"
fi

echo "Head unit: Windows CE and Qt declarations, BearSSL, simulator"
clone ayastrebov/sensus-apps 97c155a177b0cc81a5e22436d7ef82a7ad2ca07d
make -s -C deps/ayastrebov/sensus-apps/source/OpenIHU/sdk libs >/dev/null

echo "Python packages for the tools and the simulator"
[ -x deps/venv/bin/pip ] || python3 -m venv deps/venv
deps/venv/bin/pip install -q --disable-pip-version-check -r tools/requirements.txt

# Zig brings clang, musl and libc++ for ARM. The patch makes musl call src/platform/syscalls.c
# where it would call the Linux kernel.
echo "Compiler for the head unit"
if [ ! -f deps/zig/complete ]; then
  rm -rf deps/zig deps/wheels
  deps/venv/bin/pip download -q --disable-pip-version-check --no-deps -d deps/wheels \
    --only-binary :all: --platform manylinux_2_12_x86_64 "ziglang==$ZIG"
  wheel=$(ls deps/wheels/ziglang-"$ZIG"-*.whl)
  check "$ZIG_SHA256" "$wheel"
  mkdir -p deps/zig
  python3 -m zipfile -e "$wheel" deps/zig
  patch -s -p1 -d deps/zig/ziglang <third_party/patches/musl-ce.patch
  chmod +x deps/zig/ziglang/zig
  rm -rf deps/wheels
  touch deps/zig/complete
fi

# The patch keeps small tables small: the program has one fixed place in memory.
echo "FFmpeg"
if [ ! -f deps/ffmpeg/complete ]; then
  rm -rf deps/ffmpeg
  curl -sSfL --retry 3 -o deps/ffmpeg.tar.gz \
    "https://codeload.github.com/FFmpeg/FFmpeg/tar.gz/refs/tags/$FFMPEG"
  check "$FFMPEG_SHA256" deps/ffmpeg.tar.gz
  mkdir -p deps/ffmpeg
  tar xzf deps/ffmpeg.tar.gz -C deps/ffmpeg --strip-components=1
  rm deps/ffmpeg.tar.gz
  patch -s -p1 -d deps/ffmpeg <third_party/patches/ffmpeg-small.patch
  touch deps/ffmpeg/complete
fi

echo "JavaScript packages: for the runtime, and for make format and make lint"
(cd src/runtime && npm ci --silent --no-audit --no-fund)
npm ci --silent --no-audit --no-fund

echo "Ready. Next: make desktop"
