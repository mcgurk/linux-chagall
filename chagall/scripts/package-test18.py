#!/usr/bin/env python3
"""Package a tested SM-T805 Test16 image for BOOT. Never flash."""
import argparse
import hashlib
import io
from pathlib import Path
import struct
import tarfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("boot_backup", type=Path)
parser.add_argument("tested_image", type=Path)
parser.add_argument("expected_sha256", help="Digest recorded when testing recovery")
parser.add_argument("output", type=Path)
args = parser.parse_args()
stock = args.boot_backup.read_bytes()
data = args.tested_image.read_bytes()
if len(stock) != 8388608 or not 2048 < len(data) <= len(stock):
    parser.error("Unexpected partition or image size")
if hashlib.sha256(data).hexdigest() != args.expected_sha256.lower():
    parser.error("Tested image digest mismatch")
for image in (stock, data):
    h = struct.unpack_from("<10I", image, 8)
    if image[:8] != b"ANDROID!" or (h[1], h[6], h[7], h[8]) != (
            0x10008000, 0x10000100, 2048, 0):
        parser.error("Unexpected boot header")
size = h[0]
if (h[2] or h[4] or size <= 4096 or
        len(data) != 2064 + ((size + 2047) // 2048) * 2048 or
        not data.endswith(b"SEANDROIDENFORCE") or
        struct.unpack_from("<III", data, 2048 + 36) != (0x016f2818, 0, size)):
    parser.error("Unexpected Test16 layout")
buf = io.BytesIO()
with tarfile.open(fileobj=buf, mode="w", format=tarfile.USTAR_FORMAT) as tar:
    entry = tarfile.TarInfo("boot.img")
    entry.size = len(data)
    tar.addfile(entry, io.BytesIO(data))
buf.seek(0)
with tarfile.open(fileobj=buf) as tar:
    if tar.getnames() != ["boot.img"] or tar.extractfile("boot.img").read() != data:
        parser.error("Archive verification failed")
with args.output.open("xb") as out:
    out.write(buf.getvalue())
print(hashlib.sha256(buf.getvalue()).hexdigest(), args.output)
