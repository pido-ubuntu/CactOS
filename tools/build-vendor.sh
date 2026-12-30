#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
z=${ZIG:-zig}
"$z" cc -target aarch64-linux-android -fPIC -Os -fno-stack-protector -c src/propbridge.c -o out/prop.o
"$z" ld.lld -m aarch64elf -shared --allow-shlib-undefined -soname libprops_cact.so -z now -z max-page-size=4096 out/prop.o runtime/lib64/libc.so -o runtime/lib64/libprops_cact.so
"$z" cc -target aarch64-linux-musl -static -s -Os src/dnshook.c -o runtime/bin/dns-hook
mkdir -p runtime/fallback
# Empty optional SONAME only. Real vendor implementation always takes precedence.
"$z" ld.lld -m aarch64elf -shared -soname vendor.mediatek.hardware.gpu@1.0.so --allow-shlib-undefined /dev/null -o runtime/fallback/vendor.mediatek.hardware.gpu@1.0.so
