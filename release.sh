#!/bin/sh
# Builds the ready-made downloads for every platform into downloads. Needs: python3 -m pip install ziglang
set -e
V=$(sed -n 's/^#define WW_VERSION "\(.*\)"/\1/p' ww_transform.c); O=downloads; mkdir -p $O; rm -f $O/ww_transform-*
make build/runtime_s.h
b() { python3 -m ziglang cc -target "$1" $3 -O2 -s -Ibuild -o "$O/$2" ww_transform.c asm6502.c sha1.c; echo "$2"; }
b x86_64-windows-gnu     ww_transform-$V-windows.exe
b x86_64-macos           ww_transform-$V-mac-intel
b aarch64-macos          ww_transform-$V-mac-apple-silicon
b x86_64-linux-musl      ww_transform-$V-linux-pc
b arm-linux-musleabihf   ww_transform-$V-retropie "-mcpu=arm1176jzf_s"
b aarch64-linux-musl     ww_transform-$V-linux-arm64
rm -f $O/*.pdb
(cd $O && sha256sum ww_transform-$V-* > SHA256SUMS)
