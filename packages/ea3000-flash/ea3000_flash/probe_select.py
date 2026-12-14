# Copyright (c) 2026 Everactive, Inc. All rights reserved.
"""Choose a J-Link or MCU-Link before either debug backend is loaded.

pyOCD and a direct ctypes load of libjlinkarm segfault in the same process.
Callers scan USB (or trust an explicit --probe) and import only one backend.
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass
from pathlib import Path

PROBE_AUTO = "auto"
PROBE_JLINK = "jlink"
PROBE_MCU_LINK = "mcu-link"
PROBE_CHOICES = (PROBE_AUTO, PROBE_JLINK, PROBE_MCU_LINK)

SEGGER_VID = "1366"
_SYSFS_DEFAULT = Path("/sys/bus/usb/devices")


@dataclass(frozen=True)
class UsbProbe:
    """One USB debug probe visible without opening a debug library."""

    kind: str
    serial: str
    product: str
    ident: str


def add_probe_arguments(parser: argparse.ArgumentParser) -> None:
    """Add --probe and a string --serial-number. J-Link serials are parsed later."""
    parser.add_argument(
        "--probe",
        choices=PROBE_CHOICES,
        default=PROBE_AUTO,
        help="Debug probe (default: auto). auto uses a J-Link when one is "
        "attached, otherwise an MCU-Link. If both are attached, auto stays on "
        "the J-Link unless this is mcu-link.",
    )
    parser.add_argument(
        "--serial-number",
        default=None,
        help="USB serial of the probe to use (J-Link number or MCU-Link id)",
    )


def scan_usb_probes(root: Path | None = None) -> tuple[bool, list[UsbProbe]]:
    """Return (scanned, probes).

    scanned is False when sysfs is missing (macOS). An empty list with
    scanned True means the host was checked and no supported probe is attached.
    """
    sysfs = root if root is not None else _SYSFS_DEFAULT
    if not sysfs.is_dir():
        return False, []

    found: list[UsbProbe] = []
    for entry in sorted(sysfs.iterdir()):
        vendor = _read_text(entry / "idVendor").lower()
        if not vendor:
            continue
        product = _read_text(entry / "product")
        serial = _read_text(entry / "serial")
        if vendor == SEGGER_VID:
            kind = PROBE_JLINK
        elif "mcu-link" in product.casefold():
            kind = PROBE_MCU_LINK
        else:
            continue
        ident = serial or entry.name
        found.append(UsbProbe(kind=kind, serial=serial, product=product, ident=ident))
    return True, found


def choose_probe(
    mode: str,
    probes: list[UsbProbe],
    serial: str | None,
    *,
    scanned: bool = True,
) -> UsbProbe:
    """Pick the probe for this command.

    When the host cannot be scanned, auto and jlink stay on the J-Link path
    so existing hosts without sysfs keep working. Pass --probe mcu-link there
    to select the MCU-Link backend.
    """
    wanted = serial.strip() if isinstance(serial, str) else None
    if wanted == "":
        wanted = None

    if not scanned:
        kind = PROBE_MCU_LINK if mode == PROBE_MCU_LINK else PROBE_JLINK
        ident = wanted or ""
        return UsbProbe(kind=kind, serial=ident, product="", ident=ident)

    if mode not in PROBE_CHOICES:
        raise RuntimeError(f"Unknown probe mode {mode!r}")

    jlinks = [probe for probe in probes if probe.kind == PROBE_JLINK]
    mcus = [probe for probe in probes if probe.kind == PROBE_MCU_LINK]

    if mode == PROBE_AUTO and wanted:
        j_hit = _match(jlinks, wanted)
        m_hit = _match(mcus, wanted)
        if j_hit:
            return _only(j_hit, PROBE_JLINK)
        if m_hit and not jlinks:
            return _only(m_hit, PROBE_MCU_LINK)
        if m_hit and jlinks:
            raise RuntimeError(
                "Both a J-Link and an MCU-Link are attached. "
                "The J-Link is used unless you pass --probe mcu-link."
            )
        raise RuntimeError(
            f"Serial {wanted!r} is not a connected J-Link or MCU-Link "
            f"(attached: {_describe(probes)})."
        )

    if mode == PROBE_MCU_LINK:
        kind, pool = PROBE_MCU_LINK, mcus
    elif mode == PROBE_JLINK or jlinks:
        kind, pool = PROBE_JLINK, jlinks
    elif mcus:
        kind, pool = PROBE_MCU_LINK, mcus
    else:
        raise RuntimeError(
            "No J-Link or MCU-Link found over USB. "
            "On WSL run: usbipd list / usbipd attach --wsl"
        )

    if not pool:
        raise RuntimeError(f"No {kind} probe found (attached: {_describe(probes)}).")

    if wanted:
        pool = _match(pool, wanted)
        if not pool:
            raise RuntimeError(
                f"{kind} serial {wanted!r} not found (attached: {_describe(probes)})."
            )
    return _only(pool, kind)


def jlink_serial_number(probe: UsbProbe) -> int | None:
    """Integer serial for JLINKARM_EMU_SelectByUSBSN, or None to take the only probe."""
    if probe.kind != PROBE_JLINK or not probe.serial:
        return None
    try:
        return int(probe.serial, 10)
    except ValueError as exc:
        raise RuntimeError(
            f"J-Link serial {probe.serial!r} is not an integer. "
            "Pass the number printed by list-probes."
        ) from exc


def _match(probes: list[UsbProbe], serial: str) -> list[UsbProbe]:
    wanted = serial.casefold()
    return [
        probe
        for probe in probes
        if probe.serial.casefold() == wanted or probe.ident.casefold() == wanted
    ]


def _only(probes: list[UsbProbe], kind: str) -> UsbProbe:
    if len(probes) > 1:
        ids = ", ".join(probe.ident for probe in probes)
        raise RuntimeError(f"Multiple {kind} probes ({ids}). Pass --serial-number.")
    return probes[0]


def _describe(probes: list[UsbProbe]) -> str:
    if not probes:
        return "none"
    return ", ".join(f"{probe.kind} {probe.ident}" for probe in probes)


def _read_text(path: Path) -> str:
    try:
        return path.read_text(encoding="utf-8", errors="replace").strip()
    except OSError:
        return ""
