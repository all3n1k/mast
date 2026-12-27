#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/graphics/mixed.sh: a program whose Direct3D 9 is Mullion's and whose Direct3D 11 is D3DMetal's. Without a copy of Apple's Game
# Porting Toolkit in the usual place both are Mullion's, which this says.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=${OUT:-$PWD/build/tests/mixed}
rm -rf "${out:?}" && mkdir -p "$out"
mast=${MAST:-$PWD/build/mast.framework/Helpers/mast}
export MAST_CONTAINERS="$out/containers" MAST_TRANSLATIONS="$out/translations" MAST_LOGS=none MAST_CHOICES="$out/choices.conf"
unset MAST_BRIDGES MTL_HUD_ENABLED
x86_64-w64-mingw32-gcc -O2 -Wall -static tests/graphics/mixed.c -o "$out/mixed.exe" -ld3d9 -ld3d11 -ldxgi -ldxguid -ld3dcompiler_47
[ -d "$HOME/Library/Application Support/Mast/D3DMetal" ] || echo "no D3DMetal here: Mullion alone"
bad=0
for engine in D3DMetal Mullion; do
  printf 'choices 1\ngame\nbridges %s\n' "$engine" > "$MAST_CHOICES"
  got=$(perl -e 'alarm 60; exec @ARGV' "$mast" run "$out/mixed.exe" 2> "$out/$engine.txt" | tr -d '\r')
  [ "$got" = "mixed: 0 wrong" ] || { echo "$engine: '$got' ($(tail -1 "$out/$engine.txt"))"; bad=1; }
done
[ $bad = 0 ] && echo "mixed: passed" || { echo "mixed: failed"; exit 1; }
