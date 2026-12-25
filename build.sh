#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Pleroma, all of it, into site/: the emulator, the installer with the firmware inside, the guide and the package.
#   FM1B_OPEN_TC  pi32v2-llvm's bin/ (default ~/.pi32v2-llvm/current/bin; tools/setup_open_tc.sh fetches it on Linux)
#   AC79_SDK      the three SDK files a package carries (default: base/.toolchain/ac79-sdk, fetched if missing)
#   node and npm  for Claude's helper, Pleroma.mcpb
#   emcc          Emscripten, for the emulator; else clang with a WASI C library (tools/wasi/emcc)
set -e
cd "$(dirname "$0")"
OUT="${OUT:-site}"
SDK=cpu/wl82/tools/uboot.boot
export FM1B_OPEN_TC="${FM1B_OPEN_TC:-$HOME/.pi32v2-llvm/current/bin}"
if [ ! -x "$FM1B_OPEN_TC/clang" ]; then
    echo "build.sh: no pi32v2-llvm in $FM1B_OPEN_TC"
    echo "  Get it for this computer: https://github.com/jvitkauskas/pi32v2-llvm/releases (tested with pi32v2-23.1.8-4)"
    echo "  Unpack it, then: FM1B_OPEN_TC=/where/it/is/bin ./build.sh"
    exit 1
fi
python3 -c "import PIL" 2>/dev/null || { echo "build.sh: Python needs Pillow, for the fonts: python3 -m pip install pillow"; exit 1; }
[ -f base/bsp/chip/fm1_cpu1.h ] || git submodule update --init --recursive
if [ ! -f "${AC79_SDK:-/none}/$SDK" ] && [ ! -f "base/.toolchain/ac79-sdk/$SDK" ] && [ ! -f "$HOME/fw-AC79_AIoT_SDK/$SDK" ]; then
    base/tools/setup_toolchain.sh --only ac79-sdk
fi
mkdir -p "$OUT" build/shots docs/img
# nothing of the last build may be taken for this one's, should it stop halfway
rm -f "$OUT"/Pleroma\ *.html "$OUT/pleroma.fwsc" "$OUT/SHA256SUMS" app/build/pleroma*.fwsc app/build/emu/app.wasm
command -v emcc >/dev/null 2>&1 || PATH="$PWD/tools/wasi:$PATH"
web=1
python3 base/tools/build.py app --web >build/web.log 2>&1 || { web=0; rm -f app/build/emu/app.wasm; }
sh tests/run_tests.sh
python3 - <<'P'
import pathlib
from PIL import Image
for f in pathlib.Path("build/shots").glob("screen-*.png"):       # (the simulator writes them uncompressed: 173 KB each, not 3)
    im = Image.open(f).convert("RGB")
    colors = [c for _, c in im.getcolors(256) or []]               # (exactly its own colors, or as it is if it has more)
    if colors:
        at, packed = {c: i for i, c in enumerate(colors)}, Image.new("P", im.size)
        packed.putpalette([v for c in colors for v in c])
        packed.putdata([at[c] for c in im.getdata()])
        im = packed
    im.save(pathlib.Path("docs/img") / f.name, optimize=True)
P
# X.Y.Z or X.Y.Z-beta in app/app.h is a release with an identity of its own (FM-1_365XXYYZZ); with -dev, a development build
VERSION=$(sed -n 's/^#define APP_VERSION "\(.*\)"/\1/p' app/app.h)
case "$VERSION" in
*-dev) python3 base/tools/build.py app >build/fm1.log 2>&1 || { tail -20 build/fm1.log; exit 1; } ;;
*)  python3 base/tools/build.py app --release "$VERSION" >build/fm1.log 2>&1 || { tail -20 build/fm1.log; exit 1; }
    mv "app/build/pleroma-$VERSION.fwsc" app/build/pleroma.fwsc ;;
esac
grep '^  ok' build/fm1.log
[ -f app/build/pleroma.fwsc ] || { echo "build.sh: no package was made"; exit 1; }
if grep "64-bit multiplies inlined beside loads" build/fm1.log; then
    echo "build.sh: that can crash an FM-1 (base/bsp/docs/CPU.md). Stopped."; exit 1
fi
python3 tools/make_installer.py app/build/pleroma.fwsc "$OUT"
python3 tools/make_guide.py docs/guide.html "$OUT/Pleroma Guide.html"
cp app/build/pleroma.fwsc "$OUT/"
if [ "$web" = 1 ]; then
    python3 tools/make_emulator.py app/build/emu/app.wasm "$OUT/Pleroma Emulator.html"
else
    echo "build.sh: NO EMULATOR was made (build/web.log says why; it needs Emscripten: brew install emscripten)"
fi
if command -v npm >/dev/null 2>&1; then
    tools/make_mcpb.sh "$OUT/Pleroma.mcpb" || echo "build.sh: Pleroma.mcpb was not rebuilt (npm could not fetch its USB MIDI package)"
else
    echo "build.sh: Pleroma.mcpb was not rebuilt (it needs Node.js: brew install node)"
fi
(cd "$OUT" && python3 - <<'P'
import hashlib, pathlib
f = [p for p in sorted(pathlib.Path(".").iterdir()) if p.is_file() and p.name != "SHA256SUMS"]
pathlib.Path("SHA256SUMS").write_text("".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in f))
P
)
echo "build.sh: done, in $OUT/"
