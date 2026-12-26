#!/bin/sh
# SPDX-License-Identifier: MIT
#
# Fails if a program for the head unit uses an instruction that the processor of an IHU 3.0, a
# Cortex-A9, does not have: division of whole numbers, and multiply-add in one step. Such a program
# runs on an IHU 3.2 and crashes on a 3.0.
#
#   check-processor.sh build/device/engine.elf ...
set -eu

newer='[[:space:]](sdiv|udiv|vfma|vfms|vfnma|vfnms)[.[:space:]]'
listing=$(mktemp)
trap 'rm -f "$listing"' EXIT

for program in "$@"; do
  case $program in
    *.exe) triple=thumbv7 ;; # Windows CE's own mark is unknown to llvm
    *) triple=armv7 ;;
  esac
  llvm-objdump -d --triple=$triple --mattr=+hwdiv-arm,+hwdiv,+vfp4,+neon "$program" >"$listing"
  if grep -E -m 5 "$newer" "$listing"; then
    echo "$program: not for the IHU 3.0" >&2
    exit 1
  fi
done
