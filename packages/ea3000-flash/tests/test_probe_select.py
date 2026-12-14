# Copyright (c) 2026 Everactive, Inc. All rights reserved.
"""USB probe selection for J-Link and MCU-Link."""

from __future__ import annotations

from pathlib import Path

import pytest

from ea3000_flash.probe_select import (
    PROBE_AUTO,
    PROBE_JLINK,
    PROBE_MCU_LINK,
    choose_probe,
    jlink_serial_number,
    scan_usb_probes,
)


def _device(root: Path, name: str, vendor: str, product: str, serial: str) -> None:
    entry = root / name
    entry.mkdir()
    (entry / "idVendor").write_text(vendor + "\n")
    (entry / "idProduct").write_text("0101\n")
    (entry / "product").write_text(product + "\n")
    if serial:
        (entry / "serial").write_text(serial + "\n")


def test_scan_classifies_jlink_and_mcu_link(tmp_path: Path):
    _device(tmp_path, "1-1", "1366", "J-Link", "111")
    _device(tmp_path, "1-2", "1fc9", "MCU-Link CMSIS-DAP", "ABC")
    _device(tmp_path, "1-3", "1d6b", "xHCI Host Controller", "")
    iface = tmp_path / "1-2:1.0"
    iface.mkdir()
    (iface / "bInterfaceClass").write_text("ff\n")

    scanned, probes = scan_usb_probes(tmp_path)
    assert scanned is True
    assert [(probe.kind, probe.ident) for probe in probes] == [
        (PROBE_JLINK, "111"),
        (PROBE_MCU_LINK, "ABC"),
    ]


def test_segger_vid_stays_jlink_even_if_product_mentions_mcu_link(tmp_path: Path):
    _device(tmp_path, "2-1", "1366", "MCU-Link", "9")
    _scanned, probes = scan_usb_probes(tmp_path)
    assert [probe.kind for probe in probes] == [PROBE_JLINK]


def test_auto_uses_only_attached_kind():
    jlink = _probe(PROBE_JLINK, "10")
    mcu = _probe(PROBE_MCU_LINK, "AA")
    assert choose_probe(PROBE_AUTO, [jlink], None).kind == PROBE_JLINK
    assert choose_probe(PROBE_AUTO, [mcu], None).kind == PROBE_MCU_LINK


def test_auto_prefers_jlink_when_both_are_attached():
    jlink = _probe(PROBE_JLINK, "10")
    mcu = _probe(PROBE_MCU_LINK, "AA")
    chosen = choose_probe(PROBE_AUTO, [jlink, mcu], None)
    assert chosen.kind == PROBE_JLINK
    assert chosen.serial == "10"


def test_flag_selects_mcu_link_when_both_are_attached():
    jlink = _probe(PROBE_JLINK, "10")
    mcu = _probe(PROBE_MCU_LINK, "AA")
    chosen = choose_probe(PROBE_MCU_LINK, [jlink, mcu], None)
    assert chosen.kind == PROBE_MCU_LINK


def test_jlink_flag_does_not_take_an_mcu_link():
    mcu = _probe(PROBE_MCU_LINK, "AA")
    with pytest.raises(RuntimeError, match="No jlink probe"):
        choose_probe(PROBE_JLINK, [mcu], None)


def test_serial_of_mcu_link_requires_flag_when_jlink_is_also_attached():
    jlink = _probe(PROBE_JLINK, "10")
    mcu = _probe(PROBE_MCU_LINK, "AA")
    with pytest.raises(RuntimeError, match="--probe mcu-link"):
        choose_probe(PROBE_AUTO, [jlink, mcu], "AA")


def test_serial_selects_the_only_mcu_link():
    mcu = _probe(PROBE_MCU_LINK, "AA")
    other = _probe(PROBE_MCU_LINK, "BB")
    chosen = choose_probe(PROBE_AUTO, [mcu, other], "bb")
    assert chosen.ident == "BB"


def test_multiple_jlinks_require_a_serial():
    probes = [_probe(PROBE_JLINK, "1"), _probe(PROBE_JLINK, "2")]
    with pytest.raises(RuntimeError, match="Multiple jlink"):
        choose_probe(PROBE_AUTO, probes, None)


def test_missing_sysfs_keeps_the_jlink_default(tmp_path: Path):
    missing = tmp_path / "no-sysfs"
    scanned, probes = scan_usb_probes(missing)
    assert scanned is False
    assert probes == []
    chosen = choose_probe(PROBE_AUTO, probes, None, scanned=False)
    assert chosen.kind == PROBE_JLINK
    forced = choose_probe(PROBE_MCU_LINK, probes, "ZZ", scanned=False)
    assert forced.kind == PROBE_MCU_LINK
    assert forced.serial == "ZZ"


def test_jlink_serial_parses_decimal():
    assert jlink_serial_number(_probe(PROBE_JLINK, "42")) == 42
    assert jlink_serial_number(_probe(PROBE_JLINK, "")) is None
    with pytest.raises(RuntimeError, match="not an integer"):
        jlink_serial_number(_probe(PROBE_JLINK, "ABC"))


def _probe(kind: str, serial: str):
    from ea3000_flash.probe_select import UsbProbe

    return UsbProbe(kind=kind, serial=serial, product="", ident=serial or "bus")
