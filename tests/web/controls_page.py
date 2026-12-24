#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The pages of controls in a real Chrome: under the emulator, and the installer's Controls tab with an FM-1 stood in for by
the emulator's firmware behind Chrome's Web MIDI. Needs Playwright and Chrome, so it is run by hand:
    tests/web/controls_page.py [SITE_DIR] [SHOTS_DIR]"""
import base64
import sys
from pathlib import Path

from playwright.sync_api import sync_playwright

root = Path(__file__).resolve().parent.parent.parent
site = Path(sys.argv[1] if len(sys.argv) > 1 else root / "site").resolve()
shots = Path(sys.argv[2]) if len(sys.argv) > 2 else None
fails = 0


def check(ok, what):
    global fails
    print(f"  {'ok  ' if ok else 'FAIL'} {what}")
    fails += not ok


# an FM-1 for Web MIDI: the firmware itself, rendered in the page to keep its time
FAKE = """(() => {
  const ears = new Set(), hear = d => ears.forEach(f => f({ data: new Uint8Array(d) }));
  const input = { name: 'Pleroma', id: 'in', state: 'connected', type: 'input', open: async () => {}, addEventListener: (t, f) => ears.add(f), removeEventListener: (t, f) => ears.delete(f) };
  const output = { name: 'Pleroma', id: 'out', state: 'connected', type: 'output', open: async () => {}, send: d => { d = Array.from(d);
    if (d[1] === 0x7D && d[2] === 0x53 && d[3] === 0x52) { if (d[4] === 1) setTimeout(() => hear([0xF0, 0x7D, 0x53, 0x52, 1, 1, ...[...'Pleroma'].map(c => c.charCodeAt(0)), 0, 0xF7]), 5); }
    else { new Uint8Array(mem.buffer, ex.web_sx_in_buf(), d.length).set(d); ex.web_sx_in(d.length); } } };
  let mem, ex, ms = 0;
  const wasi = { clock_time_get: (i, p, o) => { new DataView(mem.buffer).setBigUint64(o, BigInt(Math.round(ms)) * 1000000n, true); return 0; }, fd_write: (f, i, n, o) => { new DataView(mem.buffer).setUint32(o, 0, true); return 0; }, proc_exit: () => {},
    environ_sizes_get: (n, s) => { const v = new DataView(mem.buffer); v.setUint32(n, 0, true); v.setUint32(s, 0, true); return 0; } };
  const bytes = Uint8Array.from(atob('%s'), c => c.charCodeAt(0));
  navigator.requestMIDIAccess = async () => {
    if (!ex) {
      const { instance } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: new Proxy(wasi, { get: (t, k) => k in t ? t[k] : () => 0 }), env: new Proxy({}, { get: () => () => 0 }) });
      ex = window.__fm1 = instance.exports; mem = ex.memory; if (ex._initialize) ex._initialize(); ex.web_master(4096); ex.web_buttons(0); ex.web_boot();
      setInterval(() => { for (const end = ms + 10; ms < end; ms += 128 / 44.1) ex.web_render(128);
        const n = ex.web_sx_out_len(); if (n) { const a = new Uint8Array(mem.buffer, ex.web_sx_out_buf(), n).slice(); ex.web_sx_out_clear(); for (let s = 0, i = 0; i < n; i++) { if (a[i] === 0xF0) s = i; if (a[i] === 0xF7) hear(a.slice(s, i + 1)); } } }, 10);
    }
    return { inputs: new Map([['in', input]]), outputs: new Map([['out', output]]), addEventListener() {}, sysexEnabled: true };
  };
})();"""

with sync_playwright() as p:
    b = p.chromium.launch(executable_path="/usr/bin/google-chrome", args=["--no-sandbox", "--autoplay-policy=no-user-gesture-required"])

    def works(g, where, turn):
        """everything a hand can do on the page. turn(encoder, clicks): the FM-1's own knob"""
        value = lambda key: g.eval_on_selector(f'[data-key="{key}"] :is(input[type=range], select)', "e => +e.value")
        g.wait_for_function("document.getElementById('plc-status').textContent.includes('Pleroma 0.')", timeout=15000)
        g.wait_for_timeout(700)
        check(not g.locator("#plc.offline").count(), f"{where}: connected: {g.inner_text('#plc-status')}")
        g.locator("#plc").evaluate("e => e.scrollIntoView()"); m = g.locator(".plc-map").bounding_box()
        g.mouse.move(m["x"] + m["width"] * .3, m["y"] + m["height"] * .3); g.mouse.down()
        g.mouse.move(m["x"] + m["width"] * .75, m["y"] + m["height"] * .25, steps=8); g.mouse.up()
        g.wait_for_timeout(700)
        x, y = value("map.x"), value("map.y")
        check(185 < x < 210 and 195 < y < 230, f"{where}: the cursor follows a drag over the map ({x}, {y})")
        g.click("text=Undo"); g.wait_for_timeout(500)
        check(value("map.x") == 120 and value("map.y") == 90, f"{where}: Undo takes the whole drag back")
        g.locator('[data-key="fx.drive"] input').focus(); [g.keyboard.press("ArrowRight") for _ in range(5)]; g.wait_for_timeout(600)
        check(value("fx.drive") == 5 and "EDITED" in g.inner_text(".plc-where"), f"{where}: a slider by the keyboard, and it says EDITED")
        g.click('[data-key="rhythm"] input[value="2"]'); g.wait_for_timeout(500)
        check(g.locator(".plc-steps i.on").count() == 7, f"{where}: EUCLID shows its seven hits")
        g.locator(".plc-wave").nth(3).click(); g.wait_for_timeout(500)
        check("127 of 128" in g.inner_text(".plc-sub"), f"{where}: a wavetable goes dark")
        g.click("#plc .plc-row >> text=Compare"); g.wait_for_timeout(700)
        check(value("fx.drive") == 0 and "SAVED SCENE" in g.inner_text(".plc-where"), f"{where}: Compare plays the saved scene")
        g.click("text=Back to yours"); g.wait_for_timeout(700)
        check(value("fx.drive") == 5, f"{where}: and yours again")
        turn(6, 3); g.wait_for_timeout(1200)
        check(value("map.scatter") > 55, f"{where}: a knob turned on the FM-1 moves here ({value('map.scatter')})")
        g.click("#plc .plc-row >> text=Play"); g.wait_for_timeout(1500)
        check("4 notes" in g.inner_text(".plc-where") and g.locator(".dot.hit").count() > 0, f"{where}: Play, and the map flashes")
        if shots:
            g.screenshot(path=str(shots / f"controls-{where}.png"), full_page=True)
        g.click("#plc .plc-row >> text=Stop"); g.wait_for_timeout(300); g.click("#plc .plc-row >> text=/^Save$/")
        g.select_option("#plc-to", "4"); g.fill("#plc-name", "from the web"); g.click(".plc-dialog button[type=submit]")
        g.wait_for_function("/^Saved/.test(document.getElementById('plc-status').textContent)", timeout=20000)
        check(g.eval_on_selector("#plc-slot", "s => s.selectedOptions[0].textContent") == "U05 FROM THE WEB", f"{where}: saved under its name")
        check("line 6, turn KNOB 1" in g.get_attribute('[data-key="settings.screen_speed"] .plc-at', "title"), f"{where}: the way to a setting")
        small = g.evaluate("[...document.querySelectorAll('#plc :is(button, select, input[type=range])')].filter(e => e.getClientRects().length && !e.matches('.plc-wave')).filter(e => e.getBoundingClientRect().height < 43).length")
        check(small == 0, f"{where}: everything is large enough to press ({small} are not)")

    errs = []
    g = b.new_page(viewport={"width": 1360, "height": 900}); g.on("pageerror", lambda e: errs.append(str(e)))
    g.goto(f"file://{site}/Pleroma Emulator.html"); g.click(".off")
    works(g, "emulator", lambda enc, n: g.evaluate(f"send({{ type: 'enc', role: {enc}, n: {n} }})"))
    g.click("#sideBtn"); g.wait_for_timeout(500)
    check(g.evaluate("document.documentElement.scrollWidth <= innerWidth"), "side by side fits")
    if shots:
        g.screenshot(path=str(shots / "controls-side.png"))
    wasm = g.evaluate("WASM_B64")
    g = b.new_page(viewport={"width": 1360, "height": 900}); g.on("pageerror", lambda e: errs.append(str(e)))
    g.add_init_script(FAKE % wasm)
    g.goto(f"file://{site}/Pleroma Installer.html"); check(g.locator("main").is_visible(), "installer: opens on Install")
    g.click("#tab-controls"); check(not g.locator("main").is_visible() and g.locator(".plc-map").is_visible(), "installer: the Controls tab")
    g.click("#plc >> text=/^Connect$/") if g.locator("#plc >> text=/^Connect$/").is_visible() else None
    works(g, "installer", lambda enc, n: g.evaluate(f"__fm1.web_enc({enc}, {n})"))
    for page in ("Emulator", "Installer", "Guide"):
        g = b.new_page(viewport={"width": 390, "height": 800}); g.on("pageerror", lambda e: errs.append(str(e)))
        g.goto(f"file://{site}/Pleroma {page}.html#controls"); g.wait_for_timeout(500)
        check(g.evaluate("document.documentElement.scrollWidth") <= 390, f"{page} fits a phone")
        if shots:
            g.screenshot(path=str(shots / f"phone-{page}.png"), full_page=page != "Guide")
    check(not errs, f"no errors on any page {errs[:3]}")
    b.close()
sys.exit(1 if fails else 0)
