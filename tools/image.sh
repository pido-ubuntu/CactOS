#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT
mkdir "$root/bin" "$root/etc"
cp -R system/apps system/apk "$root/"
touch "$root/etc/dhcpcd.conf"
cp -R runtime/lib64 "$root/"
cp -R runtime/fallback "$root/"
ln -s /vendor "$root/vendor"
ln -s /vendor/firmware "$root/etc/firmware"
cp runtime/bin/* "$root/bin/"
chmod 755 "$root/bin" "$root/lib64" "$root/bin/"*
chmod 644 "$root/lib64/"*
cp out/cactus-arm64 "$root/bin/cactos"
chmod 755 "$root" "$root/bin/cactos"
echo 'CactOS 0.9.14 cactus ARM64' > "$root/etc/release"
img=out/cactos-0.9.14-system.img
rm -f "$img"
mke2fs -q -t ext4 -b 4096 -I 256 -O none,filetype,extent,sparse_super,large_file -L CACTOS06 -U 63616374-7573-4606-8877-001006000001 -E lazy_itable_init=0 -d "$root" "$img" 4096
e2fsck -fn "$img"
