# Copyright (c) 2026 Everactive, Inc. All rights reserved.
"""Gen3 EA3000 chip bring-up for SWD programming."""

from __future__ import annotations

from ea3000_flash.memmap import MemMap


class EA3000Chip:
    BOOT_ALIAS_FLASH = 0
    BOOT_ALIAS_RAM = 3
    MEMORY_ALL_SRAM = 0xFFFFFFFFFFFFFFFF
    ON_CHIP_BUFFER = 0x70002000
    SIM_PORT_BASE = 0x00000010

    def __init__(self) -> None:
        self._mapobj = MemMap()
        self._mapobj.load_default()

    def mem_write(self, location: str | int, value: int) -> None:
        self._mapobj.write_loc(location, value)

    def mem_read(self, location: str | int) -> int:
        return self._mapobj.read_loc(location)

    def set_core_config(self, **kwargs) -> None:
        if "reset_type" in kwargs:
            if kwargs["reset_type"] == "local":
                self.mem_write(".m0_global_rst_en", 0)
            elif kwargs["reset_type"] == "global":
                self.mem_write(".m0_global_rst_en", 1)

        if "boot_alias" in kwargs:
            if kwargs["boot_alias"] == "flash":
                self.mem_write("M0_ALIAS", self.BOOT_ALIAS_FLASH)
            elif kwargs["boot_alias"] == "ram":
                self.mem_write("M0_ALIAS", self.BOOT_ALIAS_RAM)

    def memory_turn_on(self, banks: int = MEMORY_ALL_SRAM) -> None:
        banks_31_0 = (banks >> 0) & 0xFFFFFFFF
        banks_63_32 = (banks >> 32) & 0xFFFFFFFF
        if banks_31_0:
            self.mem_write("MEM_EN_PWR_31_0", self.mem_read("MEM_EN_PWR_31_0") | banks_31_0)
        if banks_63_32:
            self.mem_write("MEM_EN_PWR_63_32", self.mem_read("MEM_EN_PWR_63_32") | banks_63_32)
