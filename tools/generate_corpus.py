#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The corpus: 256 patches spread evenly over a map of how they SOUND, written to app/dsp/corpus_data.h.

    tools/generate_corpus.py [--seed 7] [--candidates 4000] [--out app/dsp/corpus_data.h]

Thousands of random patches are rendered through the firmware's own C engine (tools/render_lib.c), measured, and 256 kept:
    x  brightness: the centre of the spectrum
    y  noise and snap: how little the sound repeats from cycle to cycle, and how much of it is in the first 10 ms
Both are ranks, so the map fills evenly; the 256 are picked farthest first, the five engines in equal shares. Each patch's
level byte evens its loudness out. The same seed gives the same file. Needs a C compiler and numpy."""
import argparse
import ctypes
import subprocess
import tempfile
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parent.parent
SR, HZ, N, BATCH = 44117.647, 261.63, 4096, 256
FIELDS = ["x", "y", "engine", "a", "b", "c", "d", "pick", "drop", "decay", "cutoff", "level"]
ENGINES = ["FM", "WAVE", "PLUCK", "NOISE", "VOICE"]


def library():
    so = Path(tempfile.mkdtemp()) / "render.so"
    subprocess.run(["cc", "-std=c11", "-O2", "-ffp-contract=off", "-shared", "-fPIC", f"-I{ROOT}/base/include", f"-I{ROOT}/app/dsp",
                    str(ROOT / "tools/render_lib.c"), str(ROOT / "app/dsp/pl_scene.c"), "-o", str(so)], check=True)
    lib = ctypes.CDLL(str(so))
    lib.lib_render.argtypes = [ctypes.c_void_p, ctypes.c_float, ctypes.c_void_p, ctypes.c_uint32]
    lib.lib_init()
    assert lib.lib_patch_size() == len(FIELDS)
    return lib


def render(lib, p, hz=HZ):
    out = np.zeros((len(p), N), np.float32)
    for i, row in enumerate(p):
        one = row.copy()
        lib.lib_render(one.ctypes.data, hz, out[i].ctypes.data, N)
    return out.astype(float)


def measure(y):
    spec = np.abs(np.fft.rfft(y * (.5 + .5 * np.cos(np.pi * np.arange(N) / N)))) ** 2
    f = np.arange(spec.shape[1])
    s = spec[:, 8:1100]
    bright = np.log((s * f[8:1100]).sum(1) / (s.sum(1) + 1e-12))
    rep = np.zeros(len(y))
    for lag in (168, 169):                               # one cycle of C4: 1 when every cycle is alike, 0 for noise
        a, b = y[:, 60:3000], y[:, 60 + lag:3000 + lag]
        rep = np.maximum(rep, (a * b).sum(1) / np.sqrt((a * a).sum(1) * (b * b).sum(1) + 1e-12))
    snap = (y[:, :441] ** 2).sum(1) / ((y ** 2).sum(1) + 1e-12)
    rms = np.sqrt((y[:, :3500] ** 2).mean(1))
    return bright, 2 * (1 - rep) + .9 * np.minimum(1, snap), rms


def rank(v):
    r = np.empty(len(v))
    r[np.argsort(v, kind="stable")] = np.arange(len(v))
    return r / (len(v) - 1) * 255


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--seed", type=int, default=7)
    ap.add_argument("--candidates", type=int, default=4000)
    ap.add_argument("--out", type=Path, default=ROOT / "app/dsp/corpus_data.h")
    o = ap.parse_args()
    rng, lib, each = np.random.RandomState(o.seed), library(), o.candidates // 5
    n = each * 5
    p = rng.randint(0, 256, (n, len(FIELDS))).astype(np.uint8)
    p[:, 0:2] = 0
    p[:, 2] = np.repeat(np.arange(5), each)
    p[:, 7] = np.where(p[:, 2] == 0, rng.randint(0, 14, n), rng.randint(0, 128, n))
    p[:, 8] = np.where(rng.rand(n) < .6, 0, 24 * rng.rand(n) * rng.rand(n))
    p[:, 11] = 28                                        # a gain of 1, to be measured
    bright, noisy, rms = (np.concatenate(m) for m in zip(*[measure(render(lib, p[i:i + BATCH])) for i in range(0, n, BATCH)]))
    level = .17 / (rms + 1e-9) * 28
    ok = (level <= 255) & np.isfinite(bright + noisy)
    print(f"{n} rendered, {n - ok.sum()} too quiet to use")
    p, bright, noisy, level = p[ok], bright[ok], noisy[ok], level[ok]
    p[:, 11] = np.clip(np.round(level), 1, 255)
    x, y = rank(bright), rank(noisy)
    left, got, far = [52, 51, 51, 51, 51], [], np.full(len(p), 1e9)
    i = int(np.argmin((x - 128) ** 2 + (y - 128) ** 2))
    while True:
        got.append(i)
        left[p[i, 2]] -= 1
        if len(got) == 256:
            break
        far = np.minimum(far, (x - x[i]) ** 2 + (y - y[i]) ** 2)
        far[i] = -1
        i = int(np.argmax(np.where(np.array(left)[p[:, 2]] > 0, far, -2)))
    p[:, 0], p[:, 1] = np.round(x), np.round(y)
    c = p[got]
    c = c[np.lexsort((c[:, 1], c[:, 0], c[:, 2]))]       # by engine, then place: easy to read, and to compare
    cells = len({(a // 32, b // 32) for a, b in c[:, :2]})
    # do they keep their places up and down the keyboard?
    corr = []
    for hz in (174.61, 783.99):
        spec = np.abs(np.fft.rfft(render(lib, c, hz) * (.5 + .5 * np.cos(np.pi * np.arange(N) / N)))) ** 2
        f = np.arange(spec.shape[1])
        corr.append(np.corrcoef(rank((spec * f).sum(1) / spec.sum(1)), rank(c[:, 0].astype(float)))[0, 1])
    L = ["/* SPDX-License-Identifier: MPL-2.0 */", f"/* Made by tools/generate_corpus.py --seed {o.seed} --candidates {o.candidates}. Don't edit. */",
         "#pragma once", '#include "pl_engine.h"', "/* " + ", ".join(FIELDS) + " */", "static const micro_patch_t corpus[PL_CORPUS] = {"]
    for e in range(5):
        L.append(f"    /* {ENGINES[e]} */")
        rows = ["{" + ", ".join(map(str, r)) + "}" for r in c[c[:, 2] == e]]
        L += ["    " + ", ".join(rows[k:k + 3]) + "," for k in range(0, len(rows), 3)]
    o.out.write_text("\n".join(L + ["};"]) + "\n")
    print(f"{o.out}: 256 patches, {cells} of 64 squares of the map filled; brightness at F3 and G5 agrees with C4's by {corr[0]:.2f} and {corr[1]:.2f}")


if __name__ == "__main__":
    main()
