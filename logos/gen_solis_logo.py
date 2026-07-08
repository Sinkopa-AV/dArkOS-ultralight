#!/usr/bin/env python3
"""Regenerate the u-boot boot logo (logos/unrotated/logo.bmp).

The SOLIS wordmark has one source of truth: solis/splash.c.  This compiles
its HOST_TEST preview, renders the fully assembled logo as a PPM, and
converts it to the 24-bit bottom-up BMP u-boot expects on the BOOT partition.

Usage (from the repo root, any machine with a C compiler):
    python3 logos/gen_solis_logo.py
"""
import os
import struct
import subprocess
import tempfile

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
out_path = os.path.join(root, "logos", "unrotated", "logo.bmp")

tmp = tempfile.mkdtemp()
exe = os.path.join(tmp, "splash-test")
ppm = os.path.join(tmp, "logo.ppm")
subprocess.run(
    ["cc", "-DHOST_TEST", "-o", exe, os.path.join(root, "solis", "splash.c")],
    check=True,
)
subprocess.run([exe, ppm], check=True)

data = open(ppm, "rb").read()
nl = data.index(b"\n")  # header is a single line: "P6 <w> <h> 255\n"
w, h = map(int, data[:nl].split()[1:3])
raster = data[nl + 1 :]

rowb = w * 3
pad = b"\0" * ((4 - rowb % 4) % 4)
out = bytearray()
for y in reversed(range(h)):  # BMP is bottom-up, BGR
    row = raster[y * rowb : (y + 1) * rowb]
    bgr = bytearray(row)
    bgr[0::3], bgr[2::3] = row[2::3], row[0::3]
    out += bgr + pad

header = struct.pack("<2sIHHI", b"BM", 54 + len(out), 0, 0, 54)
info = struct.pack("<IiiHHIIiiII", 40, w, h, 1, 24, 0, len(out), 3779, 3779, 0, 0)
with open(out_path, "wb") as f:
    f.write(header + info + out)
print(f"wrote {out_path} ({w}x{h})")
