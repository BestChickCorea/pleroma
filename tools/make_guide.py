#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The guide as one file: docs/guide.html with its images (docs/img) inside as data URIs, and the version filled in.
    tools/make_guide.py docs/guide.html "site/Pleroma Guide.html" """
import base64
import datetime
import html
import json
import os
import re
import subprocess
import sys
from pathlib import Path

root = Path(__file__).resolve().parent.parent
src = Path(sys.argv[1] if len(sys.argv) > 1 else root / "docs/guide.html")
out = Path(sys.argv[2] if len(sys.argv) > 2 else root / "site/Pleroma Guide.html")
version = os.environ.get("PLEROMA_VERSION") or re.search(r'#define APP_VERSION "([^"]+)"', (root / "app/app.h").read_text()).group(1)
emu = os.environ.get("PLEROMA_EMU_URL", "Pleroma Emulator.html")    # beside it (site/), or ../emu/ on the web site
install = os.environ.get("PLEROMA_INSTALL_URL", "https://bestchickcorea.github.io/pleroma/install/")
commit = subprocess.run(["git", "-C", str(root), "rev-parse", "--short", "HEAD"], capture_output=True, text=True).stdout.strip()
build = f"built {datetime.date.today().strftime('%-d %b %Y')} from {commit}"
page = src.read_text().replace("{{VERSION}}", version).replace("{{BUILD}}", build)
page = page.replace('href="Pleroma Emulator.html"', f'href="{emu}"').replace("{{INSTALL}}", install)



def controls_table():
    """every control, from web/control/controls.json, which is the firmware's own"""
    pages = ["HOME", "ENV", "LFO", "ARP", "ARP twice", "SEQ", "FX", "EDIT", "EDIT twice", "GLO", "ARP three times", "FX twice", "ENV twice", "ARP four times"]
    knob = ["", "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4", "ALGORITHM", "PRESETS"]
    rows = []
    for c in json.loads((root / "web/control/controls.json").read_text())["controls"]:
        where = f"line {c['knob']}, KNOB 1" if c["scope"] else knob[c["knob"]]
        words = "Which of the five kinds of sound the map plays." if c["key"] == "engines" else " ".join(c["help"].split("\n"))
        rows.append(f"<tr><td><b>{html.escape(c['label'])}</b></td><td>{'any page' if c['knob'] > 4 and not c['scope'] else pages[c['page']]}</td><td>{where}</td><td>{html.escape(words)}</td></tr>")
    return "<table><tr><th>Control</th><th>Page</th><th>Knob</th><th>What it does</th></tr>\n" + "\n".join(rows) + "</table>"


page = page.replace("{{CONTROLS}}", controls_table())


def png_bytes(f):
    """the screenshot, recompressed losslessly when Pillow is here (the simulator writes them uncompressed)"""
    try:
        import io
        from PIL import Image
        im = Image.open(f)
        if len(im.convert("RGB").getcolors(256) or []) == 0:
            return f.read_bytes()
        b = io.BytesIO()
        im.convert("RGB").quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE).save(b, "PNG", optimize=True)
        return b.getvalue()
    except Exception:
        return f.read_bytes()


def inline(m):
    f = src.parent / m.group(1)
    return f'src="data:image/png;base64,{base64.b64encode(png_bytes(f)).decode()}"'


page, n = re.subn(r'src="(img/[^"]+\.png)"', inline, page)
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text(page)
print(f"guide    {out} ({len(page)} bytes, {n} images inside)")
