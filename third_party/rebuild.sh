#!/bin/sh
# Zig 0.14.1 (absolute ZIG or zig on PATH), GNU make, GNU tar and Linux.
# Static libnl (LGPL 2.1). Replace its sources before the configure step to relink.
set -eu
cd "$(dirname "$0")"
chmod +x cc ar
for a in *.tar.*; do tar xf "$a"; done
. ./env
(cd libnl-3.7.0; ./configure --host=aarch64-linux-musl --disable-cli --disable-shared --enable-static --disable-pthreads --disable-debug --disable-doc --disable-dependency-tracking --prefix="$NET/lib" YACC=true LEX=true FLEX=true BISON=true && make -j5 lib/libnl-3.la lib/libnl-genl-3.la)
sh -e makewpa
(cd dhcpcd-10.1.0; LDFLAGS="-static -s" ./configure --host=aarch64-linux-musl --prefix=/system --rundir=/run/dhcpcd --dbdir=/run/leases --disable-privsep --disable-ipv6 --without-udev --disable-dev --disable-ntp --disable-auth && make -C src -j4 dhcpcd)
cp wpa-2.11/wpa_supplicant/wpa_supplicant dhcpcd-10.1.0/src/dhcpcd ../runtime/bin/
