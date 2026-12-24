#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Pleroma's web site, as GitHub Pages serves it, from a build's own pages (site/, or a release's pages.zip, unpacked):

    tools/make_site.py VERSION [SRC] [OUT]          (SRC: site/, OUT: build/pages)

  index.html  the front page (web/index.html)     emu/      the emulator
  install/    how to get it (web/install.html)    manual/   the guide

The folders are FM 101's. Only the links between the pages change. (.github/workflows/pages.yml)"""
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPO = "https://github.com/BestChickCorea/pleroma"
PAGES = {"Pleroma Emulator.html": "emu", "Pleroma Guide.html": "manual"}
WHERE = {**PAGES, "Pleroma Installer.html": "install"}


def main():
    version = sys.argv[1]
    src = Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "site"
    out = Path(sys.argv[3]) if len(sys.argv) > 3 else ROOT / "build" / "pages"
    shutil.rmtree(out, ignore_errors=True)
    for name, where in PAGES.items():
        page = (src / name).read_text(encoding="utf-8")
        if version not in page:
            raise SystemExit(f"{src / name} is not version {version}")
        for other, there in WHERE.items():
            page = re.sub(f'href="{re.escape(other)}(#[^"]*)?"', lambda m: f'href="../{there}/{m[1] or ""}"', page)
        left = re.findall(r'href="(Pleroma[^"]*)"', page)
        if left:
            raise SystemExit(f"{name}: a link that leads nowhere on the site: {left}")
        (out / where).mkdir(parents=True)
        (out / where / "index.html").write_text(page, encoding="utf-8")
    css = (ROOT / "web" / "index.html").read_text(encoding="utf-8").split("<style>")[1].split("</style>")[0]
    (out / "img").mkdir()
    (out / "install").mkdir()
    for name, to in (("index.html", out / "index.html"), ("install.html", out / "install" / "index.html")):
        page = (ROOT / "web" / name).read_text(encoding="utf-8")
        page = page.replace("{{CSS}}", css).replace("{{VERSION}}", version).replace("{{REPO}}", REPO)
        to.write_text(page, encoding="utf-8")
        for img in set(re.findall(r'"(?:\.\./)?img/([^"]+)"', page)):
            shutil.copyfile(ROOT / "docs" / "img" / img, out / "img" / img)
    for page in (out / "index.html", out / "install" / "index.html"):       # every link of theirs leads somewhere
        for link in re.findall(r'(?:href|src)="([^":]+)"', page.read_text(encoding="utf-8")):
            at = page.parent / link.split("#")[0]
            if not (at / "index.html" if at.is_dir() else at).exists():
                raise SystemExit(f"{page}: {link} leads nowhere")
    (out / ".nojekyll").write_text("")
    print(f"site     {out}: {version}, {sum(1 for p in out.rglob('*') if p.is_file())} files")


if __name__ == "__main__":
    main()
