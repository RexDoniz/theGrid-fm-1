#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# THE GRID test suite: DSP engine (tests/host/grid_test.c), OTA/update path against
# app/build/tron.fwsc, host simulator build, and browser WebAssembly emulator test.
#   sh tests/run_tests.sh
set -u
cd "$(dirname "$0")/.."
CC="${CC:-cc}"
PY="${PYTHON:-python3}"
export AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}"
B=app/build
OUT=$B/tests
FAIL=0
mkdir -p "$OUT"
run() {
    name="$1"; shift
    if "$@" > "$OUT/$name.log" 2>&1; then
        echo "  ok   $name"
    else
        echo "  FAIL $name (see $OUT/$name.log)"
        tail -15 "$OUT/$name.log" | sed 's/^/       /'
        FAIL=1
    fi
}
run grid-dsp sh -c "$CC -O2 -ffp-contract=off -std=c99 -Wall -DEN_HOST -Iapp/dsp -Ibase/include \
    -o $OUT/grid_test tests/host/grid_test.c app/dsp/grid.c -lm && $OUT/grid_test"
if [ -f $B/tron.fwsc ]; then
    run ota-entry sh -c "$CC -w -o $OUT/ota_test base/tests/ota_test.c && $OUT/ota_test $B/tron.fwsc"
    run update-loader sh -c "head -c 100000 $B/tron.bin > $OUT/old_app.bin && \
        $PY base/tools/fm1pkg_make.py $OUT/old_app.bin $B/loader/ota.bin $OUT/old.fwsc >/dev/null && \
        $CC -w -o $OUT/ldr_test base/tests/ldr_test.c && $OUT/ldr_test $OUT/old.fwsc $B/tron.fwsc"
else
    echo "  skip update path (no $B/tron.fwsc: ./build.sh)"
fi
run host-build sh build.sh --host
if command -v emcc >/dev/null 2>&1; then
    run emu sh -c "sh build.sh --web && node tests/host/emu_test.mjs $B/emu/app.wasm"
else
    echo "  skip emu (no emcc)"
fi
[ $FAIL -eq 0 ] && echo "all tests passed" || echo "TESTS FAILED"
exit $FAIL
