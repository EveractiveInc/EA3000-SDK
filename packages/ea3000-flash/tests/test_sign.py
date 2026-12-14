# Copyright (c) 2026 Everactive, Inc. All rights reserved.
"""Unit tests for ea3000-flash."""

from __future__ import annotations

import struct
import zlib

from ea3000_flash.sign import sign_image


def test_sign_appends_crc_footer():
    original = bytearray(616)
    original[512:528] = b"ea3000-sdk\x00".ljust(16, b"\x00")
    original[528:544] = b"0.1.0-dev\x00".ljust(16, b"\x00")
    original[544:560] = b"sdk\x00".ljust(16, b"\x00")
    original[564:612] = b"830-00050".ljust(48, b"\x00")

    signed = sign_image(original)
    assert len(signed) == 616 + 4

    crc32_offset = struct.unpack("<I", signed[560:564])[0]
    assert crc32_offset == 616

    expected_crc = zlib.crc32(signed[:-4])
    actual_crc = int.from_bytes(signed[-4:], "big")
    assert actual_crc == expected_crc
