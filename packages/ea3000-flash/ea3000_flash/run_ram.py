# Copyright (c) 2026 Everactive, Inc. All rights reserved.
"""Load a RAM-linked Debug ELF over SWD and start the core (no GDB)."""

from __future__ import annotations

import argparse
import struct
import sys
from pathlib import Path

from ea3000_flash.jlink import JLinkARM
from ea3000_flash.probe_select import PROBE_MCU_LINK, add_probe_arguments

# Gen3 bring-up (match .vscode/launch.json Debug RAM path)
M0_RST = 0x4000201C
M0_ALIAS = 0x40002020
MEM_EN_PWR_LO = 0x40004028
MEM_EN_PWR_HI = 0x4000402C
MEM_EN_RTN_LO = 0x40007068
MEM_EN_RTN_HI = 0x4000706C
VTOR_ADDR = 0xE000ED08
PT_LOAD = 1


def _parse_elf_loads(path: Path) -> tuple[list[tuple[int, bytes]], int, int, int]:
    """Return (loads, sp, entry, ram_vtor_hint)."""
    data = path.read_bytes()
    if data[:4] != b"\x7fELF":
        raise RuntimeError(f"Not an ELF file: {path}")
    if data[4] != 1 or data[5] != 1:
        raise RuntimeError("Only 32-bit little-endian ELF is supported")

    e_entry, e_phoff = struct.unpack_from("<II", data, 24)
    e_phentsize, e_phnum = struct.unpack_from("<HH", data, 42)

    loads: list[tuple[int, bytes]] = []
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_offset, _p_vaddr, p_paddr, p_filesz, p_memsz, _p_flags, _p_align = (
            struct.unpack_from("<IIIIIIII", data, off)
        )
        if p_type != PT_LOAD or p_filesz == 0:
            continue
        chunk = data[p_offset : p_offset + p_filesz]
        if len(chunk) != p_filesz:
            raise RuntimeError(f"ELF truncated reading PT_LOAD @{p_paddr:#x}")
        loads.append((p_paddr, chunk))
        if p_memsz > p_filesz:
            loads.append((p_paddr + p_filesz, b"\x00" * (p_memsz - p_filesz)))

    if not loads:
        raise RuntimeError("No PT_LOAD segments in ELF")

    loads_sorted = sorted(loads, key=lambda x: x[0])
    base = loads_sorted[0][0]
    sp, reset = 0, e_entry
    for paddr, chunk in loads_sorted:
        if paddr <= base and paddr + len(chunk) >= base + 8:
            rel = base - paddr
            sp, reset = struct.unpack_from("<II", chunk, rel)
            break

    entry = reset if reset else e_entry
    # SDK RAM-debug places __isr_vectors_ram (with trace markers) at 0x70007000
    ram_vtor = 0x70007000
    return loads, sp, entry, ram_vtor


def _bringup_ram(jlink: JLinkARM) -> None:
    jlink.write_memory(M0_RST, 0x00010001)
    jlink.Reset()
    jlink.write_memory(MEM_EN_PWR_LO, 0xFFFFFFFF)
    jlink.write_memory(MEM_EN_PWR_HI, 0xFFFFFFFF)
    jlink.write_memory(MEM_EN_RTN_LO, 0)
    jlink.write_memory(MEM_EN_RTN_HI, 0)
    jlink.write_memory(M0_ALIAS, 0x00000003)  # RAM @ 0x0
    jlink.write_memory(M0_RST, 0x00000000)


def load_ram_image(
    jlink,
    elf_path: Path,
    *,
    serial_number: int | str | None,
    swd_speed: int,
    close_when_done: bool = True,
    probe_kind: str | None = None,
) -> None:
    """Bring up SRAM, load ELF, set SP/PC/VTOR, Go.

    When ``close_when_done`` is False, leave the J-Link session open so the
    caller can poll SWD without reconnecting. Closing immediately after Go can
    leave the image unreadable for a follow-up open; once the core has been
    running, a later plain ``trace`` reconnect usually works.
    """
    elf_path = elf_path.resolve()
    if not elf_path.is_file():
        raise RuntimeError(f"ELF not found: {elf_path}")

    loads, sp, entry, ram_vtor = _parse_elf_loads(elf_path)
    print(
        f"Loading {elf_path.name}: {len(loads)} segments, "
        f"SP=0x{sp:08X} PC=0x{entry:08X}",
        flush=True,
    )

    try:
        open_kwargs = {
            "speed_khz": swd_speed,
            "reset_target": True,
            "serial_number": serial_number,
            "halt": True,
        }
        if probe_kind is not None:
            open_kwargs["probe_kind"] = probe_kind
        jlink.open_target(**open_kwargs)
        _bringup_ram(jlink)
        jlink.Halt()

        for paddr, chunk in loads:
            off = 0
            while off < len(chunk):
                piece = chunk[off : off + 1024]
                rc = jlink.write_block(paddr + off, len(piece), piece, 0)
                if rc < 0:
                    raise RuntimeError(f"WriteMem failed @0x{paddr + off:08X} rc={rc}")
                off += len(piece)
            print(f"  wrote {len(chunk):5d} B @ 0x{paddr:08X}", flush=True)

        jlink.write_memory(VTOR_ADDR, ram_vtor)
        if jlink.set_sp_pc(sp, entry) < 0:
            raise RuntimeError("Failed to set SP/PC")

        jlink.Go()
        print("Core running (RAM Debug image).", flush=True)
    except Exception:
        jlink.close_target()
        raise
    else:
        if close_when_done:
            jlink.close_target()


def run_ram_mculink(
    elf_path: Path,
    *,
    serial_number: str | None,
    swd_speed: int,
) -> int:
    """Load a RAM Debug ELF with pyOCD. Does not open libjlinkarm."""
    from ea3000_flash.pyocd_target import PyOcdTarget

    session = PyOcdTarget()
    try:
        load_ram_image(
            session,
            elf_path,
            serial_number=serial_number,
            swd_speed=swd_speed,
            close_when_done=True,
            probe_kind=PROBE_MCU_LINK,
        )
        print(
            "Core left running. Attach with: ea3000-flash trace\n"
            "(If markers are missing, use: ea3000-flash trace --run-ram <elf>)",
            flush=True,
        )
        return 0
    except Exception as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1


def run_ram(
    elf_path: Path,
    *,
    serial_number: int | None,
    swd_speed: int,
    jlink_lib: str | None,
) -> int:
    jlink = JLinkARM(jlink_lib)
    try:
        load_ram_image(
            jlink,
            elf_path,
            serial_number=serial_number,
            swd_speed=swd_speed,
            close_when_done=True,
        )
        print(
            "Core left running. Attach with: ea3000-flash trace\n"
            "(If markers are missing, use: ea3000-flash trace --run-ram <elf>)",
            flush=True,
        )
        return 0
    except Exception as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1


def add_run_ram_parser(subparsers: argparse._SubParsersAction) -> None:
    p = subparsers.add_parser(
        "run-ram",
        help="Load a RAM-linked Debug ELF over SWD and start it (then use 'trace')",
    )
    p.add_argument(
        "elf",
        type=Path,
        help="Debug ELF, e.g. build/arm-examples-debug/examples/hello_led/hello_led",
    )
    add_probe_arguments(p)
    p.add_argument("--swd-speed", type=int, default=1000)
    p.add_argument("--jlinklib", default=None)
