#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p build
${CC:-arm-linux-gnueabihf-gcc} -O1 -g -marm -march=armv7-a -mfpu=neon-vfpv4 \
  -static -pthread src/loader.c src/setjmp.S -o build/abloader -lm
