#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
z=${ZIG:-zig}
for n in compat androidtest; do
 "$z" cc -target aarch64-linux-android -fPIC -Os -fno-stack-protector -c src/$n.c -o out/$n.o
done
"$z" ld.lld -m aarch64elf -shared --allow-shlib-undefined -soname libcactandroid.so -z now -z max-page-size=4096 out/compat.o runtime/lib64/libc.so -o runtime/lib64/libcactandroid.so
"$z" ld.lld -m aarch64elf -pie --dynamic-linker=/system/bin/linker64 --allow-shlib-undefined -z now -z max-page-size=4096 -e _start out/androidtest.o runtime/lib64/libcactandroid.so runtime/lib64/libc.so -o runtime/bin/androidtest
