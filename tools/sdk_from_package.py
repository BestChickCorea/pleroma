#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The three JieLi AC79 SDK files that every FM-1 package carries (Apache-2.0), out of a package you already have, for a
computer that can't reach gitee.com. Each is kept only if its SHA-256 is the one base/tools/build.py pins.
    tools/sdk_from_package.py PACKAGE.fwsc base/.toolchain/ac79-sdk"""
import hashlib, re, struct, sys
from pathlib import Path
root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / "base/tools"))
import fm1pkg_make as mk
pins = dict(re.findall(r'"((?:cfg/)?[a-z_]+\.(?:boot|bin))": "([0-9a-f]{64})"', (root / "base/tools/build.py").read_text()))
pkg = Path(sys.argv[1]).read_bytes()
out = Path(sys.argv[2]) / "cpu/wl82/tools"
head = bytearray(b"\x00" * 32); head[:32] = struct.pack("<H", mk.crc16(mk.FLASH_HDR)) + mk.FLASH_HDR; mk.enc(head, 0, 32)
def flashes():
    for wrap in (None,):
        at = pkg.find(bytes(head))
        while at >= 0:
            yield at
            at = pkg.find(bytes(head), at + 1)
def parse(e):
    crc, dcrc, off, size, fl, rs, ix, nm = struct.unpack("<HHIIBBH16s", e)
    return off, size, nm.split(b"\0")[0].decode("latin1")
found = {}
for at in flashes():
    d = bytearray(pkg[at:at + 32 * 5])
    for o in range(0, len(d), 32): mk.enc(d, o, 32)
    off, size, nm = parse(bytes(d[32:64]))
    spl = bytearray(pkg[at + off:at + off + size]); mk.enc(spl, 0, 16); mk.enc(spl, 16, size - 16)
    found["uboot.boot"] = bytes(spl)
    area = bytearray(pkg[at + 0x4000:at + 0x93000]); mk.sfc(area, 0, len(area), 0, mk.KEY)
    _, blk, _ = parse(bytes(area[0:32]))
    off, size, nm = parse(bytes(area[64:96])); found["cfg_tool.bin"] = bytes(area[off:off + size])
    _, size, _ = parse(bytes(area[blk + 32:blk + 64])); found["cfg/eq_cfg_hw.bin"] = bytes(area[blk + 64:blk + 64 + size])
for n, sha in pins.items():
    if hashlib.sha256(found.get(n, b"")).hexdigest() != sha: raise SystemExit(f"{n}: not in this package, or not the pinned file")
    (out / n).parent.mkdir(parents=True, exist_ok=True); (out / n).write_bytes(found[n]); print("ok", n, len(found[n]))
