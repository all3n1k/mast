#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# tests/processes/memory.sh: images that processes share, memory that programs give back, and where mast-host is started from.
# MAST_FRAMEWORK names another package to test, OUT another folder to work in.
set -uo pipefail
cd "$(dirname "$0")/../.."
out=${OUT:-$PWD/build/tests/memory} framework=${MAST_FRAMEWORK:-$PWD/build/mast.framework} failed=0
rm -rf "${out:?}" && mkdir -p "$out"/{containers,translations,caches,apps}
place=$(mktemp -d /tmp/mastXXXXXX)
trap 'rm -rf "${place:?}"' EXIT
export TMPDIR=$place/ MAST_CONTAINERS=$out/containers MAST_TRANSLATIONS=$out/translations MAST_CACHES=$out/caches MAST_BUNDLES=$out/apps MAST_CHOICES=none MAST_LOGS=none MAST_LEFTOVERS=none
is() { if [ "$2" = "$3" ]; then echo "ok: $1"; else echo "failed: $1: '$2' instead of '$3'"; failed=1; fi; }
run() { perl -e 'alarm 60; exec @ARGV' "$framework/Helpers/mast" run "$@" 2>&1 | tr -d '\r'; }
images() { find "$place" -name 'i????????????????' | wc -l | tr -d ' '; }
for c in x86_64 i686; do
  $c-w64-mingw32-gcc -O1 -Wall -static -Wl,--dynamicbase tests/processes/memory.c -o "$out/memory-$c.exe" || exit 1
  for how in shared own; do
    is "$c, $how" "$([ $how = shared ] || export MAST_OWN_IMAGES=1; run "$out/memory-$c.exe")" "memory: 0 wrong"
  done
done
# The processes that translate for the next start may live on for a while. No file stays after the last.
for i in $(seq 1 240); do [ "$(images)" = 0 ] && break; sleep 0.5; done
is "no shared image stays" "$(images)" 0
# The Dock keeps an icon of what ran from /Applications, so mast-host goes elsewhere, see host/home.c: with each package's own helpers.
export MAST_HOST_HOME=$out/home
is "from a home of its own" "$(run "$out/memory-x86_64.exe")" "memory: 0 wrong"
is "its helpers" "$(ls "$out"/home/*/Helpers 2>&1 | tr '\n' ' ')" "$(cd "$framework/Helpers" && ls -d mast-host*.app | tr '\n' ' ')"
exit $failed
