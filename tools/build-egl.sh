#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
z=${ZIG:-zig}
mkdir -p out
"$z" cc -target aarch64-linux-android -Os -fno-stack-protector -fPIE -c src/egltest.c -o out/egl.o
"$z" ld.lld -m aarch64elf -pie --dynamic-linker=/system/bin/linker64 --allow-shlib-undefined -z now -z max-page-size=4096 -e _start out/egl.o runtime/lib64/libc.so runtime/lib64/libdl.so -o runtime/bin/egltest
"$z" cc -target aarch64-linux-android -Os -fno-stack-protector -fPIE -c src/glbench.c -o out/gbench.o
"$z" ld.lld -m aarch64elf -pie --dynamic-linker=/system/bin/linker64 --allow-shlib-undefined -z now -z max-page-size=4096 -e _start out/gbench.o runtime/lib64/libc.so runtime/lib64/libdl.so -o runtime/bin/glbench
