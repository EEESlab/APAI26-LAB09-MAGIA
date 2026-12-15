#!/bin/bash
# Check that the MAGIA setup works: build the SDK's hello world and run it in GVSoC.
# Run inside the container, from any folder:  ./run.sh [tiles]   (tiles = 1, 2 or 4; default 2)

# Sourcing it (`source run.sh`, `. run.sh`) would run `set -e` and `exit` in your own terminal
# and close it: refuse.
if [ "${BASH_SOURCE[0]}" != "$0" ]; then
    echo "Run this script, don't source it:  ${BASH_SOURCE[0]}"; return 1
fi
set -euo pipefail

# The SDK as seen from the repo: magia-sdk/ at the repo root, a symlink to /app/magia-sdk that
# the devcontainer creates. Files you edit under magia-sdk/ are the ones built here.
REPO=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
SDK=$REPO/magia-sdk
if [ ! -d "$SDK" ]; then
    echo "FAIL: $SDK not found. Create it with:  ln -sfn /app/magia-sdk \"$SDK\""; exit 1
fi
TILES=${1:-2}
LOG=$(mktemp)

echo "== Building test_helloworld for a ${TILES}x${TILES} mesh"
if ! make -C "$SDK" build tiles="$TILES" test=test_helloworld > "$LOG" 2>&1; then
    tail -30 "$LOG"; echo "FAIL: build failed (full log: $LOG)"; exit 1
fi

echo "== Running it in GVSoC"
if ! make -C "$SDK" run tiles="$TILES" test=test_helloworld platform=gvsoc > "$LOG" 2>&1; then
    tail -30 "$LOG"; echo "FAIL: simulation failed (full log: $LOG)"; exit 1
fi
grep '^Hello world!' "$LOG" || true

expected=$((TILES * TILES))
n=$(grep -c '^Hello world! -123$' "$LOG" || true)
if [ "$n" -ne "$expected" ]; then
    echo "FAIL: expected $expected tiles to say hello, got $n (full log: $LOG)"; exit 1
fi
rm -f "$LOG"
echo "== OK: all $expected tiles said hello. Your setup works."
