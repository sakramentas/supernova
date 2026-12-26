#!/bin/sh
# SPDX-License-Identifier: MIT
#
# Builds the few parts of FFmpeg that src/media uses.
#
#   build-ffmpeg.sh desktop|device OUTPUT_DIR [asan]
#
# It does its work once: a file "done" in OUTPUT_DIR says that nothing is left to do.
# After a change here, remove OUTPUT_DIR. JOBS=n limits the number of compilers at work.
#
# The configuration is LGPL 2.1 or later: no GPL part is switched on.
set -eu

target=$1
out=$2
sanitize=${3:-}

cd "$(dirname "$0")/../.."
root=$PWD
mkdir -p "$out"
out=$(cd "$out" && pwd)
[ -f "$out/done" ] && exit 0
cd "$out"

# Writes the programs that FFmpeg's makefiles take for a cross compiler. The processor flags are
# those of mk/toolchain.mk, except that NEON stays possible in FFmpeg's assembler files: src/media
# decides when the program runs whether it is used.
write_device_tools() {
  zig=$root/deps/zig/ziglang/zig
  # FFmpeg passes GCC's processor flags, but zig has names of its own, so those are dropped.
  # A complete program (no -c, -E or -S) also needs what src/platform/syscalls.c provides; the
  # makefiles build such programs only to find out what the compiler can do.
  cat > zig-cc <<X
#!/bin/sh
n=\$#
link=1
while [ \$n -gt 0 ]; do
  arg=\$1
  shift
  n=\$((n - 1))
  case \$arg in
    -march=* | -mcpu=* | -mfpu=* | -mfloat-abi=*) ;;
    -c | -E | -S) link=; set -- "\$@" "\$arg" ;;
    *) set -- "\$@" "\$arg" ;;
  esac
done
[ -n "\$link" ] && set -- "\$@" $out/stub.o
exec $zig cc -target arm-linux-musleabi -mcpu=cortex_a9-neon-d32+strict_align -mfloat-abi=softfp -mtp=soft -fno-sanitize=all "\$@"
X
  printf '#!/bin/sh\nexec %s ar "$@"\n' "$zig" > zig-ar
  printf '#!/bin/sh\nexec %s ranlib "$@"\n' "$zig" > zig-ranlib
  chmod +x zig-cc zig-ar zig-ranlib
  cat > stub.c <<X
unsigned long __ce_tp;
long __ce_syscall(long n, long a, long b, long c, long d, long e, long f) { return -38; }
X
  "$zig" cc -target arm-linux-musleabi -c stub.c -o stub.o
}

if [ "$target" = device ]; then
  write_device_tools
  # The unit's processor is used without unaligned access, as in mk/toolchain.mk.
  set -- --enable-cross-compile --target-os=linux --arch=arm --cpu=armv7-a \
    --cc="$out/zig-cc" --ar="$out/zig-ar" --ranlib="$out/zig-ranlib" --nm=llvm-nm --strip=true \
    --disable-fast-unaligned --disable-setend
else
  # FFmpeg's assembler files for PCs would need another tool, nasm.
  set -- --cc=clang --disable-asm
  if [ -n "$sanitize" ]; then
    set -- "$@" --extra-cflags=-fsanitize=address --extra-ldflags=-fsanitize=address
  fi
fi

# Everything off, then only what the player needs. There is no network in it, because the bytes
# come through src/media/source.h, and there are no threads: the player is a single one.
"$root/deps/ffmpeg/configure" "$@" --pkg-config=false \
  --disable-everything --disable-programs --disable-doc --disable-network --disable-pthreads \
  --disable-avdevice --disable-avfilter --disable-swscale --disable-postproc \
  --disable-autodetect --disable-debug \
  --optflags='-O3 -fno-math-errno -fno-signed-zeros' \
  --enable-decoder=h264,aac,mp3float,vp8,vp9,opus,vorbis \
  --enable-parser=h264,aac,mpegaudio,vp8,vp9,opus,vorbis \
  --enable-demuxer=mov,mpegts,aac,mp3,matroska,ogg \
  --enable-bsf=vp9_superframe_split > configure.txt 2>&1 || {
  tail -5 configure.txt
  exit 1
}
make -s -j"${JOBS:-$(nproc)}" > make.txt 2>&1 || {
  grep -m5 -E "error|Error" make.txt
  exit 1
}
touch done
