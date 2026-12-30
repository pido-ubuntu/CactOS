#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p out
sh tools/build-egl.sh
sh tools/build-gles.sh
sh tools/build-compat.sh
sh tools/build-vendor.sh
for pair in arm64:aarch64-linux-musl; do
    arch=${pair%:*}
    target=${pair#*:}
    "${ZIG:-zig}" build-obj src/digest.zig -target "$target" -O ReleaseSmall -femit-bin=out/digest.o
    "${ZIG:-zig}" cc -target "$target" -Os -static -s -Wall -Wextra -Werror -fno-ident src/init.c out/digest.o -o out/cactus-"$arch"
done
"${ZIG:-zig}" cc -target aarch64-linux-musl -Os -static -s -Wall -Wextra -Werror src/start.c -o out/stage1
python3 tools/ramfs.py
