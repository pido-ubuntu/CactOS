#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
z=${ZIG:-zig}
mkdir -p out
"$z" cc -target aarch64-linux-android -Os -fno-stack-protector -fPIE -c src/gles.c -o out/render.o
"$z" ld.lld -m aarch64elf -pie --dynamic-linker=/system/bin/linker64 --allow-shlib-undefined -z now -z max-page-size=4096 -e _start out/render.o runtime/lib64/libc.so runtime/lib64/libdl.so -o runtime/bin/renderer
