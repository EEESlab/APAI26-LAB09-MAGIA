#!/bin/bash
# Smoke test of the MAGIA image: hello world and an mgc-generated GEMM on a 2x2 mesh in GVSoC.
set -euo pipefail
cd "$MAGIA_SDK_HOME"
LOG=$(mktemp)

echo "== hello world"
make build tiles=2 test=test_helloworld > "$LOG" 2>&1 || { tail -30 "$LOG"; exit 1; }
make run tiles=2 test=test_helloworld platform=gvsoc > "$LOG" 2>&1 || { tail -30 "$LOG"; exit 1; }
n=$(grep -c '^Hello world! -123$' "$LOG" || true)
[ "$n" -eq 4 ] || { echo "FAIL: expected 4 hello worlds, got $n"; tail -30 "$LOG"; exit 1; }
echo "   OK: 4 tiles said hello"

echo "== mgc: regenerate mm_os and check it matches the committed kernel"
python mgc/mgcc.py kernels/mgc_kernels/mm_os/mm_os.mgc \
    --header tests/magia/mgc/mm_os_mgc/include/test.h \
    -o kernels/mgc_kernels/mm_os/src/mgc_mm_os.c --test tests/magia/mgc/mm_os_mgc/src/test.c
git -C kernels diff --exit-code --stat || { echo "FAIL: mgcc output differs from the committed kernel"; exit 1; }
echo "   OK"

echo "== mgc: build and run test_mm_os_mgc"
make build tiles=2 test=test_mm_os_mgc > "$LOG" 2>&1 || { tail -30 "$LOG"; exit 1; }
make run tiles=2 test=test_mm_os_mgc platform=gvsoc > "$LOG" 2>&1 || { tail -30 "$LOG"; exit 1; }
n=$(grep -c 'Number of errors: 0' "$LOG" || true)
[ "$n" -eq 4 ] || { echo "FAIL: expected 4 tiles with 0 errors, got $n"; grep 'errors' "$LOG"; exit 1; }
echo "   OK: 4 tiles, 0 errors"
rm -f "$LOG"
echo "== smoke test passed"
