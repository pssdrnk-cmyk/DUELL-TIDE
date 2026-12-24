#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 DUELL contributors
# Download the open pi32v2-llvm (https://github.com/jvitkauskas/pi32v2-llvm, LLVM's licence) that builds the app and link it as DEST/open.
#   tools/get_open_toolchain.sh [DEST]      (default: ~/.jieli)     Linux and macOS; on Windows unpack the .zip and set FELUCCA_OPEN_TC to its bin/
# One pinned version, checked by its SHA-256 (tools/build.py checks the compiler's own revision too, OPEN_REV): another one is a new trial on a unit.
set -e
DEST="${1:-$HOME/.jieli}"
VER=23.1.8-5
case "$(uname -s)-$(uname -m)" in
Linux-x86_64)               P=linux-x64;   SHA=2263abc2e20d76c1050af14a5896f8b7d9e23c957fc85d4b1e3156a434d41567 ;;
Linux-aarch64|Linux-arm64)  P=linux-arm64; SHA=6aa0e00dfd8956e13ea497daef60da6718ab66eeb7d1583a15d7a08e45a29c49 ;;
Darwin-arm64)               P=macos-arm64; SHA=102d3fcf95e2fea6411d816d062288df16755ce949b1dfeb6e84767389c1f83a ;;
Darwin-x86_64)              P=macos-x64;   SHA=b9d7b10033d0cb93bcea38f727ce8bd0e5b4c79727524618879585be2e1cf97e ;;
*) echo "get_open_toolchain.sh: no build for $(uname -s) $(uname -m)"; exit 1 ;;
esac
F="pi32v2-llvm-$VER-$P.tar.xz"
mkdir -p "$DEST"
curl -fL --retry 3 -o "$DEST/$F" "https://github.com/jvitkauskas/pi32v2-llvm/releases/download/pi32v2-$VER/$F"
GOT="$( (sha256sum "$DEST/$F" 2>/dev/null || shasum -a 256 "$DEST/$F") | cut -d' ' -f1)"
[ "$GOT" = "$SHA" ] || { echo "get_open_toolchain.sh: $F has SHA-256 $GOT, not $SHA: nothing unpacked"; exit 1; }
tar -xJ -C "$DEST" -f "$DEST/$F"
rm -f "$DEST/$F"
[ -x "$DEST/pi32v2-llvm-$VER-$P/bin/clang" ] || { echo "get_open_toolchain.sh: no bin/clang in $F"; exit 1; }
ln -sfn "pi32v2-llvm-$VER-$P" "$DEST/open"
echo "FELUCCA_OPEN_TC=$DEST/open/bin (pi32v2-llvm $VER)"
