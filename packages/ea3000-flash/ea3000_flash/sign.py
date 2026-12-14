# Copyright (c) 2026 Everactive, Inc. All rights reserved.
"""Append CRC32 signature footer to EA3000 firmware images."""

from __future__ import annotations

import argparse
import struct
import sys
import zlib


def sign_image(image: bytearray, rev_str: str | None = None) -> bytearray:
    """Insert crc32_offset and append CRC32 footer (matches on-chip loader format)."""
    crc32_offset = len(image)
    if rev_str is not None:
        rev_override = rev_str.encode("utf-8")
        if len(rev_override) >= 15:
            raise ValueError("rev_str must be 15 characters or less")
        image[528 : 528 + len(rev_override)] = rev_override

    image[560:564] = struct.pack("<I", crc32_offset)
    crc32 = zlib.crc32(image)
    image.extend(crc32.to_bytes(4, "big"))
    return image


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Append CRC32 footer to a EA3000 .bin image")
    parser.add_argument("--in", dest="infile", required=True, help="Input raw .bin from objcopy")
    parser.add_argument("--out", dest="outfile", required=True, help="Output *_crc32.bin")
    parser.add_argument("--rev-str", dest="rev_str", default=None, help="Override rev_str in code descriptor")
    args = parser.parse_args(argv)

    with open(args.infile, "rb") as handle:
        image = bytearray(handle.read())

    crc32_offset = len(image)
    print(f"crc32_offset = {crc32_offset} bytes")

    signed = sign_image(image, rev_str=args.rev_str)
    crc32_str = f"{zlib.crc32(signed[:-4]):08x}"
    print("CRC32 = 0x" + crc32_str)

    with open(args.outfile, "wb") as handle:
        handle.write(signed)

    return 0


if __name__ == "__main__":
    sys.exit(main())
