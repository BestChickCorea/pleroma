#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Every test that runs without an FM-1. Exit 0: all passed.
set -e
cd "$(dirname "$0")/.."
mkdir -p build/shots
sh tests/engine/run.sh >build/engine.log 2>&1 &        # (the longest: beside the others)
engine=$!
python3 tests/libc_check.py
# the generated files are what their generators make
if python3 -c "import numpy" 2>/dev/null; then
    python3 tools/generate_waves.py build/wave_data.h >/dev/null
    cmp build/wave_data.h app/dsp/wave_data.h || { echo "wave_data.h is not what tools/generate_waves.py makes"; exit 1; }
    out=$(python3 tools/generate_corpus.py --out build/corpus_data.h) || exit 1
    echo "$out" | tail -1
    [ -z "$EXACT_CORPUS" ] || cmp build/corpus_data.h app/dsp/corpus_data.h || { echo "corpus_data.h is not what tools/generate_corpus.py makes"; exit 1; }
else
    echo "skipped: the generators (they need numpy)"
fi
python3 base/tools/build.py app --host >build/host.log 2>&1 || { grep -E 'error|build:' build/host.log; exit 1; }
# the same scripts again with a clock that turns in the middle of a pass, as an FM-1's does (tests/timers/ticking_cc.py)
REAL_CC="${CC:-cc}" CC="$PWD/tests/timers/ticking_cc.py" python3 base/tools/build.py app --host >build/host_ticking.log 2>&1 || { grep -E 'error|ticking_cc|build:' build/host_ticking.log; exit 1; }
for v in v021 v030 v040; do gzip -dc tests/data/$v.img.gz >build/shots/$v.img; done      # an FM-1's flash as those releases left it
for clock in "" _ticking; do
    for t in basic quiet screens timers chords fades mine upgrade; do
        out=$("app/build/host/pleroma_host$clock" "app/tests/$t.txt" build/shots 2>&1) || { echo "simulator$clock, $t:"; echo "$out" | grep -v '^  ok'; exit 1; }
        echo "simulator$clock, $t: $(echo "$out" | grep -c '^  ok') checks passed"
    done
done
if command -v node >/dev/null 2>&1 && [ -f app/build/emu/app.wasm ]; then
    out=$(node tests/emu_smoke.mjs app/build/emu/app.wasm 2>&1) || { echo "$out"; exit 1; }
    echo "$out" | tail -1
    node tests/control_test.mjs app/build/emu/app.wasm
    node tools/make_controls.mjs app/build/emu/app.wasm --check
    node tools/pleroma-mcp/test_mcp.mjs app/build/emu/app.wasm
else
    [ -z "$CI" ] || { echo "no node or no app.wasm: the emulator's test did not run"; exit 1; }
    echo "skipped: the emulator's test (it needs node and app/build/emu/app.wasm)"
fi
wait $engine || { cat build/engine.log; exit 1; }
cat build/engine.log
