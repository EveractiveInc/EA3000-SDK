# Copyright (c) 2026 Everactive, Inc. All rights reserved.
"""CLI for programming EA3000 Gen3 images over SWD."""

from __future__ import annotations

import argparse
import os
import sys
from importlib import resources

from ea3000_flash.trace_cli import add_trace_parser, run_trace, run_trace_mculink
from ea3000_flash.run_ram import add_run_ram_parser, run_ram, run_ram_mculink
from ea3000_flash.probe_select import (
    PROBE_JLINK,
    PROBE_MCU_LINK,
    add_probe_arguments,
    choose_probe,
    jlink_serial_number,
    scan_usb_probes,
)

FLASH_BOOTLOADER_ADDR = 0x0
DEFAULT_SWD_SPEED_KHZ = 1000


def _ram_loader_path() -> str:
    data_path = resources.files("ea3000_flash") / "data" / "gen3_ram_loader.bin"
    with resources.as_file(data_path) as path:
        return str(path)


def _open_target(
    *,
    serial_number: str | None,
    swd_speed: int,
    probe_kind: str,
):
    """Connect over SWD using pyOCD (same stack as embedded `ea debug flash`)."""
    # Lazy import: loading pyOCD + ctypes libjlinkarm in one process segfaults.
    from ea3000_flash.pyocd_target import open_ea3000_target

    return open_ea3000_target(
        serial_number=serial_number,
        swd_speed_khz=swd_speed,
        probe_kind=probe_kind,
    )


def probe(
    *,
    serial_number: str | None = None,
    swd_speed: int = DEFAULT_SWD_SPEED_KHZ,
    probe_kind: str = PROBE_JLINK,
) -> bool:
    try:
        with _open_target(
            serial_number=serial_number,
            swd_speed=swd_speed,
            probe_kind=probe_kind,
        ) as swd:
            mode = "pre-reset" if probe_kind == PROBE_MCU_LINK else "under-reset"
            print(f"SWD: connected to target (pyOCD, {mode})")
            _, sample = swd.read_block(0x70000000, 4)
            print(f"Sample read @0x70000000: {sample.hex()}")
            return True
    except RuntimeError as exc:
        print(str(exc), file=sys.stderr)
        os._exit(1)


def program_boot(
    image_path: str,
    *,
    serial_number: str | None = None,
    swd_speed: int = DEFAULT_SWD_SPEED_KHZ,
    bootloader_path: str | None = None,
    probe_kind: str = PROBE_JLINK,
) -> bool:
    from ea3000_flash.ea3000 import EA3000Chip
    from ea3000_flash import swd_helper as lsw

    chip = EA3000Chip()
    loader_path = bootloader_path or _ram_loader_path()
    with open(loader_path, "rb") as handle:
        ram_bootloader = handle.read()

    try:
        with _open_target(
            serial_number=serial_number,
            swd_speed=swd_speed,
            probe_kind=probe_kind,
        ) as swd:
            chip._mapobj.set_hw_iface(swd.read_memory, swd.write_memory)
            chip.set_core_config(reset_type="local", boot_alias="ram")
            chip.memory_turn_on()
            chip.mem_write("MEM_EN_RTN_31_0", 0x00000000)
            chip.mem_write("MEM_EN_RTN_63_32", 0x00000000)

            hook = lsw.Hook(swd, EA3000Chip.SIM_PORT_BASE)
            mem = lsw.Memory(swd)
            device = lsw.EFlash(mem, hook, EA3000Chip.ON_CHIP_BUFFER)

            result = False
            if lsw.load_to_ram(ram_bootloader, mem) and lsw.start_hook(hook, device.HOOK_VALUE):
                program_list = [lsw.load_image(image_path, FLASH_BOOTLOADER_ADDR)]
                result = lsw.program_images(program_list, device)
                if result:
                    print("Successful. Will reset device now")
                    swd.Reset()

            if not result:
                print("Fail")
            return result
    except RuntimeError as exc:
        print(str(exc), file=sys.stderr)
        os._exit(1)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Flash EA3000 firmware over SWD")
    subparsers = parser.add_subparsers(dest="command", required=True)

    boot = subparsers.add_parser(
        "program-boot", help="Program image to bootloader flash slot (address 0x0)"
    )
    boot.add_argument("image", help="Signed *_crc32.bin image")
    add_probe_arguments(boot)
    boot.add_argument(
        "--swd-speed",
        type=int,
        default=DEFAULT_SWD_SPEED_KHZ,
        help=f"SWD clock in kHz (default {DEFAULT_SWD_SPEED_KHZ})",
    )
    boot.add_argument("--bootloader", default=None, help="Override RAM loader blob")

    probe_cmd = subparsers.add_parser(
        "probe", help="Verify USB probe + SWD connection to the target"
    )
    add_probe_arguments(probe_cmd)
    probe_cmd.add_argument(
        "--swd-speed",
        type=int,
        default=DEFAULT_SWD_SPEED_KHZ,
        help=f"SWD clock in kHz (default {DEFAULT_SWD_SPEED_KHZ})",
    )

    subparsers.add_parser("list-probes", help="List connected J-Link and MCU-Link probes")
    add_trace_parser(subparsers)
    add_run_ram_parser(subparsers)

    args = parser.parse_args(argv)

    if args.command == "list-probes":
        return _list_probes()

    try:
        selected = _selected_probe(args.probe, args.serial_number)
    except RuntimeError as exc:
        print(str(exc), file=sys.stderr)
        return 1

    ident = selected.serial or selected.ident
    print(f"SWD probe: {selected.kind} {ident}".rstrip(), file=sys.stderr)
    pyocd_serial = selected.serial or None

    if args.command == "trace":
        if selected.kind == PROBE_MCU_LINK:
            return run_trace_mculink(
                serial_number=pyocd_serial,
                swd_speed=args.swd_speed,
                poll_hz=args.poll_hz,
                run_elf=args.run_ram,
            )
        return run_trace(
            serial_number=jlink_serial_number(selected),
            swd_speed=args.swd_speed,
            poll_hz=args.poll_hz,
            jlink_lib=args.jlinklib,
            run_elf=args.run_ram,
        )

    if args.command == "run-ram":
        if selected.kind == PROBE_MCU_LINK:
            return run_ram_mculink(
                args.elf,
                serial_number=pyocd_serial,
                swd_speed=args.swd_speed,
            )
        return run_ram(
            args.elf,
            serial_number=jlink_serial_number(selected),
            swd_speed=args.swd_speed,
            jlink_lib=args.jlinklib,
        )

    if args.command == "probe":
        ok = probe(
            serial_number=pyocd_serial,
            swd_speed=args.swd_speed,
            probe_kind=selected.kind,
        )
        return 0 if ok else 1

    if args.command == "program-boot":
        ok = program_boot(
            args.image,
            serial_number=pyocd_serial,
            swd_speed=args.swd_speed,
            bootloader_path=args.bootloader,
            probe_kind=selected.kind,
        )
        return 0 if ok else 1

    return 1


def _selected_probe(mode: str, serial_number: str | None):
    scanned, probes = scan_usb_probes()
    return choose_probe(mode, probes, serial_number, scanned=scanned)


def _list_probes() -> int:
    scanned, probes = scan_usb_probes()
    if not scanned:
        from ea3000_flash.pyocd_target import list_probes_pyocd

        rows = list_probes_pyocd()
        if not rows:
            print("No J-Link or MCU-Link probes detected.", file=sys.stderr)
            return 1
        for row in rows:
            print(row)
        return 0

    if not probes:
        print("No J-Link or MCU-Link probes detected.", file=sys.stderr)
        return 1
    for item in probes:
        print(f"{item.kind} {item.ident}")
    return 0


if __name__ == "__main__":
    # pyOCD/J-Link may segfault during interpreter teardown after probe errors.
    os._exit(main())
