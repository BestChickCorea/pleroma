#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The wavetables: 128 single cycles, 16 families of 8, written to app/dsp/wave_data.h.
    tools/generate_waves.py [app/dsp/wave_data.h]
All made here from formulas, no samples. Each is kept as 256 signed bytes at five lengths of harmonics (64, 32, 16, 8, 4),
so a high note takes one with nothing over half the sample rate. The same output every time."""
import sys
from pathlib import Path
import numpy as np

N, H = 256, 64
ph = np.arange(1024) / 1024
k = np.arange(1, H + 1)
rng = np.random.RandomState(11)
fold = lambda x: np.where((x * .25 + .25) % 1 < .5, 4 * ((x * .25 + .25) % 1) - 1, 3 - 4 * ((x * .25 + .25) % 1))


def shape(y):                       # a drawn cycle -> its harmonics (complex: cos - i sin)
    return np.fft.rfft(y)[1:H + 1] / 512


def amps(a):                        # harmonics by loudness, all sines
    return -1j * np.asarray(a, float)


g = lambda f, w: np.exp(-((k - f) / w) ** 2)
FAM = []


def fam(name, waves):
    assert len(waves) == 8, name
    FAM.append((name, waves))


drawbar = lambda s: amps([{1: s[0], 2: s[1], 3: s[2], 4: s[3], 6: s[4], 8: s[5], 10: s[6], 12: s[7], 16: s[8]}.get(i, 0) for i in k])
fam("CLASSIC", [amps(k == 1), shape(1 - 4 * np.abs(ph - .5)), amps(1 / k), amps((k % 2) / k), shape(np.maximum(0, np.sin(2 * np.pi * ph))),
                shape(np.abs(np.sin(np.pi * ph))), amps((k % 2) / k ** 1.5), amps(1 / k ** 1.5)])
fam("PULSE", [shape(np.where(ph < w, 1., 0.)) for w in (.4, .3, .25, .18, .125, .08, .05, .03)])
fam("ORGAN", [drawbar([int(c) / 8 for c in s]) for s in ("880000000", "888000000", "808080000", "868060040", "800008880", "848488848", "008080808", "888888888")])
fam("VOCAL", [amps(g(a, 1.1) + .6 * g(b, 1.3) + .25 * g(b * 1.6, 2) + .1 / k) for a, b in ((3, 5), (2, 7), (1, 9), (2, 4), (1, 3), (4, 11), (3, 14), (6, 19))])
fam("CHANT", [amps((g(a, .9) + .7 * g(b, 1) + .5 * g(c, 1.6)) * (1 + (k % 2)) + .05 / k) for a, b, c in
              ((2, 4, 9), (3, 6, 12), (1, 6, 13), (4, 7, 10), (2, 10, 15), (5, 8, 20), (1, 12, 24), (7, 9, 28))])
fam("GLASS", [amps([{1: .6, **{int(2 + rng.rand() * (8 + i * 4)): .3 + .7 * rng.rand() for _ in range(3 + i % 3)}}.get(n, 0) for n in k]) for i in range(8)])
fam("WIRE", [amps(np.where((k >= lo) & ((k - lo) % st == 0), 1 / np.maximum(k - lo + 2., 1) ** .4, 0) + .4 * (k == 1)) for lo, st in
             ((5, 2), (7, 3), (9, 2), (11, 5), (13, 3), (16, 7), (20, 4), (28, 6))])
fam("HOLLOW", [amps(np.sin(np.pi * k / (2.3 + .9 * i)) / k ** (.55 + .06 * i)) for i in range(8)])
fam("STRING", [amps(np.abs(np.sin(np.pi * k * p)) / k ** 1.1 * (1 + 1.5 * g(b, 2.5))) for p, b in ((.12, 4), (.17, 6), (.21, 9), (.28, 5), (.33, 12), (.38, 7), (.07, 15), (.45, 20))])
fam("REED", [amps(((k % 2) + e) / k ** .8 * (.2 + g(c, w))) for e, c, w in ((0, 3, 4), (.2, 5, 4), (.1, 7, 5), (.4, 4, 3), (0, 9, 6), (.3, 11, 5), (.6, 8, 8), (.05, 15, 9))])
fam("SYNC", [shape((2 * ((ph * r) % 1) - 1) * (1 - ph) ** .3) for r in (1.3, 1.6, 2.2, 2.7, 3.4, 4.3, 5.6, 7.5)])
fam("PHASE", [shape(-np.cos(2 * np.pi * np.where(ph < d, ph / d * .5, .5 + (ph - d) / (1 - d) * .5))) for d in (.38, .28, .2, .14, .1, .07, .045, .025)])
fam("FOLD", [shape(fold((1.2 + .75 * i) * np.sin(2 * np.pi * ph) + .12 * i)) for i in range(8)])
fam("TORN", [shape(fold((1 + i * .35) * np.sin(2 * np.pi * ph + (1 + i * .7) * np.sin(2 * np.pi * (1 + i % 4) * ph)))) for i in range(8)])
fam("CHIP", [shape((np.round(rng.rand(n) * 8) / 4 - 1)[(ph * n).astype(int)]) for n in (4, 6, 8, 8, 12, 16, 16, 32)])
fam("BITS", [shape(np.round(np.sin(2 * np.pi * ph + a * np.sin(4 * np.pi * ph)) * q) / q) for q, a in ((1, 0), (2, 0), (3, 0), (1, .8), (2, .8), (3, 1.4), (1, 2), (2, 2.6))])

data, bright, pics = [], [], []
t = np.arange(N) / N
for name, waves in FAM:
    for c in waves:
        c = np.array(c)
        mips = []
        full = np.sum([(c[i] * np.exp(2j * np.pi * (i + 1) * t)).real for i in range(H)], 0)
        rms = np.sqrt((full ** 2).mean())
        scale = min(.42 / rms, .98 / np.abs(full).max())          # equal loudness, as far as the peaks allow
        for top in (64, 32, 16, 8, 4):
            y = np.sum([(c[i] * np.exp(2j * np.pi * (i + 1) * t)).real for i in range(top)], 0) * scale
            mips.append(np.clip(np.round(y * 127), -127, 127).astype(int))
        data.append(mips)
        p = np.abs(c) ** 2
        bright.append(float((p * k).sum() / p.sum()))
rank = np.argsort(np.argsort(bright, kind="stable"), kind="stable") * 2
out = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent / "app/dsp/wave_data.h")
L = ["/* SPDX-License-Identifier: MPL-2.0 */", "/* Made by tools/generate_waves.py. Don't edit. 128 waves, 5 mips, 256 samples. */", "#pragma once", "#include <stdint.h>",
     "static const char *const WAVE_FAMILY[16] = {" + ", ".join(f'"{n}"' for n, _ in FAM) + "};",
     "/* where each stands from dark (0) to bright (254) */", "static const uint8_t WAVE_BRIGHT[128] = {" + ",".join(map(str, rank)) + "};",
     "static const int8_t WAVE_DATA[128][5][256] = {"]
for m in data:
    L.append("{" + ",\n".join("{" + ",".join(map(str, r)) + "}" for r in m) + "},")
L.append("};")
out.write_text("\n".join(L) + "\n")
print(f"{out}: {len(data)} waves, {len(data) * 5 * N} bytes")
