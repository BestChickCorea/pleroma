#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Pleroma's web site, as GitHub Pages serves it, from a build's own pages (site/, or a release's pages.zip, unpacked):

    tools/make_site.py VERSION [SRC] [OUT]          (SRC: site/, OUT: build/pages)

  index.html  the front page (web/index.html)     emu/      the emulator
  install/    the installer                       manual/   the guide
  claude/     Claude's helper, Pleroma.mcpb

Only the links between the pages change. (.github/workflows/pages.yml)"""
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPO = "https://github.com/BestChickCorea/pleroma"
PAGES = {"Pleroma Emulator.html": "emu", "Pleroma Guide.html": "manual", "Pleroma Installer.html": "install"}
# first on the installer page, until a real FM-1 has run Pleroma. Take it out then
CAUTION = """<div role="note" style="border:2px solid #d9822b;border-radius:10px;padding:12px 16px;margin:0 0 20px">
<p style="margin:0 0 6px"><strong>This is a beta, and no real FM-1 has run it yet.</strong> It passes its tests on a computer. Installing it is at your own risk.</p>
<p style="margin:0">First make a full copy of your FM-1 with <a href="https://github.com/jvitkauskas/m-flasher">M-Flasher</a>. Not sure? <a href="../emu/">Play it in your browser</a> instead.</p>
</div>"""


def main():
    version = sys.argv[1]
    src = Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "site"
    out = Path(sys.argv[3]) if len(sys.argv) > 3 else ROOT / "build" / "pages"
    shutil.rmtree(out, ignore_errors=True)
    for name, where in PAGES.items():
        page = (src / name).read_text(encoding="utf-8")
        # (the installer has the version from the package's identity, which has no -beta)
        if (re.sub(r"(\.0)?-.*", "", version) if where == "install" else version) not in page:
            raise SystemExit(f"{src / name} is not version {version}")
        for other, there in PAGES.items():
            page = re.sub(f'href="{re.escape(other)}(#[^"]*)?"', lambda m: f'href="../{there}/{m[1] or ""}"', page)
        page = page.replace('href="Pleroma.mcpb"', 'href="../claude/Pleroma.mcpb"')
        left = re.findall(r'href="(Pleroma[^"]*\.html[^"]*)"', page)
        if left:
            raise SystemExit(f"{name}: a link that leads nowhere on the site: {left}")
        if where == "install":
            if page.count("<main>") != 1:
                raise SystemExit(f"{name}: no one place for the caution")
            page = page.replace("<main>", "<main>\n" + CAUTION)
        (out / where).mkdir(parents=True)
        (out / where / "index.html").write_text(page, encoding="utf-8")
    (out / "claude").mkdir()
    shutil.copyfile(src / "Pleroma.mcpb", out / "claude" / "Pleroma.mcpb")
    front = (ROOT / "web" / "index.html").read_text(encoding="utf-8")
    front = front.replace("{{VERSION}}", version).replace("{{REPO}}", REPO)
    (out / "index.html").write_text(front, encoding="utf-8")
    (out / "img").mkdir()
    for img in sorted(set(re.findall(r'"img/([^"]+)"', front))):
        shutil.copyfile(ROOT / "docs" / "img" / img, out / "img" / img)
    for link in re.findall(r'(?:href|src)="([^":]+)"', front):          # every link on the front page leads somewhere
        at = out / link.split("#")[0]
        if not (at / "index.html" if at.is_dir() else at).exists():
            raise SystemExit(f"index.html: {link} leads nowhere")
    (out / ".nojekyll").write_text("")
    print(f"site     {out}: {version}, {sum(1 for p in out.rglob('*') if p.is_file())} files")


if __name__ == "__main__":
    main()
