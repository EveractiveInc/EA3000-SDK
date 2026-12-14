# Copyright (c) 2026 Everactive, Inc. All rights reserved.
"""JSON-backed register map for EA3000 Gen3 (programming bring-up only)."""

from __future__ import annotations

import json
from importlib import resources
from pathlib import Path
from typing import Any


def parse_location(location: str) -> tuple[str | None, str | None]:
    regname = None
    fieldname = None
    parts = location.split(".")
    if parts[0]:
        regname = parts[0]
    if len(parts) == 2 and parts[1]:
        fieldname = parts[1]
    return regname, fieldname


def mask_from_range(bitrange: list[int]) -> int:
    upper, lower = bitrange
    return ((1 << (upper + 1)) - 1) ^ ((1 << lower) - 1)


def shift_from_mask(mask: int) -> int:
    assert mask != 0
    shifts = 0
    walking_one = 1
    while (mask & walking_one) == 0:
        shifts += 1
        walking_one <<= 1
    return shifts


def reg_from_field(field: str, themap: dict[str, Any]) -> str | None:
    for key, value in themap.items():
        if field in value:
            return key
    return None


class MemMap:
    def __init__(self, func_read=None, func_write=None):
        self.func_read = func_read
        self.func_write = func_write
        self.the_map: dict[str, Any] = {}

    def load_json(self, path: Path) -> None:
        with open(path, "r", encoding="utf-8") as handle:
            payload = json.load(handle)
        self.the_map = payload["map"]

    def load_default(self) -> None:
        data_path = resources.files("ea3000_flash") / "data" / "ea3000_memmap.json"
        with resources.as_file(data_path) as path:
            self.load_json(path)

    def set_hw_iface(self, func_read, func_write) -> None:
        self.func_read = func_read
        self.func_write = func_write

    def get_address(self, location: str | int) -> tuple[int, int | None]:
        mask = None
        if isinstance(location, str):
            regname, fieldname = parse_location(location)
            assert regname is not None or fieldname is not None
            if regname is None:
                regname = reg_from_field(fieldname, self.the_map)
            regaddr = self.the_map[regname]["_address"]
            if fieldname is not None:
                mask = mask_from_range(self.the_map[regname][fieldname]["range"])
        elif isinstance(location, int) and location >= 0:
            regaddr = location
        else:
            raise TypeError("Invalid location type")
        return regaddr, mask

    def read_loc(self, location: str | int) -> int:
        regaddr, mask = self.get_address(location)
        value = self.func_read(regaddr)
        if mask is not None:
            value = (value & mask) >> shift_from_mask(mask)
        return value

    def write_loc(self, location: str | int, value: int) -> None:
        regaddr, mask = self.get_address(location)
        if mask is not None:
            value = (value << shift_from_mask(mask)) & mask
            cur_val = self.func_read(regaddr) & ((-1) ^ mask)
            value |= cur_val
        self.func_write(regaddr, value)
