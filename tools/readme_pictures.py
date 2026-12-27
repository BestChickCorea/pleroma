#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The README's pictures (docs/readme), of the pages and the firmware as they are. Needs Playwright, Chrome and Pillow:
    ./build.sh && tools/make_site.py VERSION && tools/readme_pictures.py"""
import io
import json
from pathlib import Path

from PIL import Image
from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parent.parent
pages, out = root / "build/pages", root / "docs/readme"
snap = json.loads((root / "web/control/controls.json").read_text())
COL = ["#ff8f6f", "#ffd45e", "#6fe3a0", "#d5e6dc", "#e09bf0"]
FONT = "system-ui, -apple-system, 'Segoe UI', sans-serif"


def shape(x, y, e, r, o):
    c, s = COL[e], f'opacity="{o:.2f}"'
    return {0: f'<circle cx="{x}" cy="{y}" r="{r}" fill="{c}" {s}/>', 1: f'<rect x="{x-r}" y="{y-r}" width="{2*r}" height="{2*r}" fill="{c}" {s}/>',
            2: f'<path d="M{x} {y-1.2*r} L{x+1.1*r} {y+r} H{x-1.1*r} Z" fill="{c}" {s}/>',
            3: f'<path d="M{x-r} {y-r} L{x+r} {y+r} M{x+r} {y-r} L{x-r} {y+r}" stroke="{c}" stroke-width="2.4" {s}/>',
            4: f'<circle cx="{x}" cy="{y}" r="{r}" fill="none" stroke="{c}" stroke-width="2.4" {s}/>'}[e]


def banner(device):
    """the map itself, right across; the ones in the cursor's circle are lit"""
    w, h, cx, cy, rx, ry = 1200, 540, 860, 270, 400, 262
    marks = ""
    for x, y, e in snap["map"]:
        px, py = 20 + x * (w - 40) / 255, h - 16 - y * (h - 32) / 255
        near = ((px - cx) / rx) ** 2 + ((py - cy) / ry) ** 2 < 1
        text = px < 545 and 60 < py < 480
        marks += shape(round(px, 1), round(py, 1), e, 7 if near else 5, .06 if text else .95 if near else .3)
    return f"""<body style="margin:0;width:{w}px;height:{h}px;position:relative;overflow:hidden;background:#0a2a20;font-family:{FONT};color:#eefaf3">
<svg width="{w}" height="{h}" style="position:absolute">{marks}<ellipse cx="{cx}" cy="{cy}" rx="{rx}" ry="{ry}" fill="#eefaf30a" stroke="#9cc4b1" stroke-width="2"/></svg>
<div style="position:absolute;left:56px;top:92px;width:520px"><div style="font-size:112px;font-weight:800;letter-spacing:-.05em;line-height:1">Pleroma</div>
<div style="font-size:33px;font-weight:600;line-height:1.28;margin-top:30px;letter-spacing:-.01em">256 tiny sounds on a map.<br>Hold a chord.<br><span style="color:#7eeaa6">Play the place.</span></div></div>
<img src="{device}" style="position:absolute;left:575px;top:84px;width:590px;transform:rotate(-3deg);filter:drop-shadow(0 24px 34px #000a)"></body>"""


def button(text, first):
    return (f'<body style="margin:0;background:transparent"><div id="b" style="display:inline-block;padding:17px 34px;border-radius:99px;font:700 24px/1 {FONT};border:3px solid #0b6b4f;'
            + ("background:#0b6b4f;color:#fff" if first else "background:#eefaf3;color:#0b4a37") + f'">{text}</div></body>')


with sync_playwright() as p:
    import base64
    b = p.chromium.launch(executable_path="/usr/bin/google-chrome", args=["--no-sandbox", "--autoplay-policy=no-user-gesture-required", "--allow-file-access-from-files"])
    uri = lambda png: "data:image/png;base64," + base64.b64encode(png).decode()

    def save(png, name, width=1200):
        im = Image.open(io.BytesIO(png)).convert("RGB")
        im.resize((width, round(im.height * width / im.width)), Image.LANCZOS).save(out / name, quality=88)

    g = b.new_page(viewport={"width": 1100, "height": 760}, device_scale_factor=2)
    g.goto(f"file://{pages}/emu/index.html"); g.click(".off"); g.wait_for_timeout(1500)
    g.wait_for_function("document.getElementById('plc-status').textContent.includes('Pleroma')")
    g.click("#plc .plc-row >> text=Play"); g.wait_for_timeout(1700); g.evaluate("scrollTo(0, 0)")
    g.add_style_tag(content="#dev { border-radius: 30px; box-shadow: none !important }")
    g.evaluate("document.documentElement.style.background = document.body.style.background = 'transparent'")
    device = g.locator("#dev").screenshot(omit_background=True)
    g.evaluate("document.documentElement.style.background = document.body.style.background = ''")
    g.set_viewport_size({"width": 1100, "height": 790}); g.evaluate("scrollTo(0, 0)"); g.wait_for_timeout(300)
    save(g.screenshot(clip={"x": 0, "y": 118, "width": 1100, "height": 690 - 24}), "emulator.jpg")
    # the map, moving: the cursor set orbiting
    g.click('[data-key="move"] input[value="1"]'); g.locator('[data-key="move.speed"] input').evaluate("e => { e.value = 85; e.oninput(); }")
    g.wait_for_timeout(1200); g.locator(".plc-mapbox").evaluate("e => e.scrollIntoView({ block: 'center' })")
    g.add_style_tag(content=".plc-mapbox { border-radius: 0 !important }")
    frames = [Image.open(io.BytesIO(g.locator(".plc-mapbox").screenshot())).convert("RGB") for _ in range(36)]
    frames = [f.resize((760, round(f.height * 760 / f.width)), Image.LANCZOS) for f in frames]
    several = Image.new("RGB", (760, frames[0].height * 6))
    for k in range(6):
        several.paste(frames[k * 6], (0, k * frames[0].height))
    pal = several.quantize(96, dither=Image.Dither.NONE)
    frames = [f.quantize(palette=pal, dither=Image.Dither.NONE) for f in frames]
    frames[0].save(out / "map.gif", save_all=True, append_images=frames[1:], duration=130, loop=0, optimize=True)
    g.set_viewport_size({"width": 1360, "height": 824}); g.locator("#plc").evaluate("e => e.scrollIntoView()"); g.wait_for_timeout(600)
    save(g.screenshot(), "controls.jpg")
    for page, name in (("install", "installer.jpg"), ("manual", "guide.jpg")):
        g = b.new_page(viewport={"width": 760 if page == "install" else 1100, "height": 460 if page == "install" else 666}, device_scale_factor=2)
        g.goto(f"file://{pages}/{page}/index.html"); g.wait_for_timeout(500); save(g.screenshot(), name)
    g = b.new_page(viewport={"width": 1200, "height": 540}, device_scale_factor=2)
    g.set_content(banner(uri(device))); g.wait_for_timeout(400); (out / "banner.png").write_bytes(b"")
    Image.open(io.BytesIO(g.screenshot())).convert("RGB").quantize(256, dither=Image.Dither.NONE).save(out / "banner.png")
    for text, name, first in (("▶&ensp;Play it now", "play", True), ("Install it", "install", False), ("All the controls", "controls-button", False), ("Read the guide", "guide-button", False), ("Get the plugin", "plugin-button", False)):
        g.set_content(button(text, first)); g.locator("#b").screenshot(path=str(out / f"{name}.png"), omit_background=True)
    b.close()
for f in sorted(out.iterdir()):
    print(f"{f.name}: {f.stat().st_size // 1024} KB")
