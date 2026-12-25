#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Stands in for the C compiler (CC) while fm1-base's build.py makes the simulator, and gives it a clock like an FM-1's at
its worst: in every pass of the main loop the millisecond turns just after the clock is first read, so a stamp taken later
in the pass is one ahead of the frame's `now`. The simulator's own clock stands still during a pass, and never shows what
that does. The program is written beside the usual one, as NAME_ticking. (tests/run_tests.sh)"""
import os
import subprocess
import sys
from pathlib import Path

args = sys.argv[1:]
at = next((i for i, a in enumerate(args) if a.endswith("plat_host.c")), None)
if at is not None:
    src = Path(args[at])
    text = src.read_text()
    clock, begin = "uint32_t plat_ms(void) { return now_ms; }", "static void sim_ms_end(int frame)\n{\n"
    if text.count(clock) != 1 or text.count(begin) != 1:
        raise SystemExit("ticking_cc.py: plat_host.c's clock or its main loop is not where it was")
    # tick_pass: the millisecond whose pass has begun; tick_ms: the one whose pass has read the clock
    text = text.replace(clock, "static uint32_t tick_ms, tick_pass;\nuint32_t plat_ms(void)\n{\n    if (tick_pass != now_ms) return now_ms;"
                        "\n    if (tick_ms != now_ms) { tick_ms = now_ms; return now_ms; }\n    return now_ms + 1u;\n}")
    text = text.replace(begin, begin + "    tick_pass = now_ms;\n")
    out = args.index("-o") + 1
    args[out] += "_ticking"
    made = Path(args[out]).with_suffix(".c")
    made.write_text(f'#line 1 "{src}"\n' + text)
    args[at:at + 1] = [f"-I{src.parent}", str(made)]
sys.exit(subprocess.run([os.environ.get("REAL_CC", "cc"), *args]).returncode)
