# Copyright (c) 2026 Everactive, Inc. All rights reserved.
"""pyOCD target session for EA3000M-915-DK SWD programming.

Imported only on the pyOCD path. Do not import this module and then construct
JLinkARM in the same process: pyOCD and a ctypes load of libjlinkarm segfault.
"""

from __future__ import annotations

import time
from contextlib import contextmanager
from typing import Iterator

from ea3000_flash.probe_select import PROBE_JLINK, PROBE_MCU_LINK

# pyOCD is imported inside functions so a J-Link ctypes process never loads it
# merely by importing helpers from this module's siblings. Callers of this
# module are already on the pyOCD path.


def _pyocd():
    from pyocd.core import exceptions as pyocd_exceptions
    from pyocd.core.session import Session

    return pyocd_exceptions, Session


def list_probes_pyocd() -> list[str]:
    """Fallback lister when sysfs is unavailable. Labels each probe's kind."""
    lines: list[str] = []
    for probe in _jlink_probes():
        lines.append(f"{PROBE_JLINK} {probe.unique_id}")
    for probe in _mcu_link_probes():
        lines.append(f"{PROBE_MCU_LINK} {probe.unique_id}")
    return lines


def _jlink_probes():
    from pyocd.probe.jlink_probe import JLinkProbe

    try:
        return list(JLinkProbe.get_all_connected_probes())
    except Exception:
        return []


def _mcu_link_probes():
    from pyocd.probe.cmsis_dap_probe import CMSISDAPProbe

    try:
        probes = list(CMSISDAPProbe.get_all_connected_probes())
    except Exception:
        return []
    return [probe for probe in probes if _is_mcu_link(probe)]


def _is_mcu_link(probe) -> bool:
    try:
        text = f"{probe.vendor_name} {probe.product_name}"
    except Exception:
        return False
    return "mcu-link" in text.casefold()


def _select_probe(probe_kind: str, serial_number: str | None):
    if probe_kind == PROBE_MCU_LINK:
        probes = _mcu_link_probes()
        missing = (
            "No MCU-Link found. Attach it with usbipd on WSL, and leave the "
            "factory CMSIS-DAP firmware installed."
        )
    elif probe_kind == PROBE_JLINK:
        probes = _jlink_probes()
        missing = (
            "No J-Link debug probe found over USB. On WSL run: "
            "usbipd list / usbipd attach --wsl"
        )
    else:
        raise RuntimeError(f"Unsupported pyOCD probe kind {probe_kind!r}")

    if serial_number:
        wanted = serial_number.casefold()
        matched = [
            probe
            for probe in probes
            if wanted == str(probe.unique_id).casefold()
            or wanted in str(probe.unique_id).casefold()
        ]
        if matched:
            probes = matched
        elif len(probes) != 1:
            raise RuntimeError(
                f'{probe_kind} serial "{serial_number}" not found among connected probes'
            )

    if not probes:
        raise RuntimeError(missing)
    if len(probes) > 1:
        ids = ", ".join(str(probe.unique_id) for probe in probes)
        raise RuntimeError(f"Multiple {probe_kind} probes detected ({ids}). Pass --serial-number.")
    return probes[0]


def _sw_emulated_reset_type(target) -> object:
    """pyOCD 0.45+ renamed ResetType.SW_EMULATED to ResetType.EMULATED."""
    reset_type = getattr(target.ResetType, "EMULATED", None)
    if reset_type is not None:
        return reset_type
    return target.ResetType.SW_EMULATED


def _format_open_error(exc: BaseException, probe_kind: str) -> str:
    pyocd_exceptions, _session = _pyocd()
    if isinstance(exc, pyocd_exceptions.ProbeError):
        if probe_kind == PROBE_MCU_LINK:
            return (
                "MCU-Link is visible to USB but pyOCD cannot open it. "
                "Re-run `usbipd attach --wsl` and make sure no other tool has the probe."
            )
        return (
            "J-Link probe is visible to USB but pyOCD cannot open it. "
            "Close SEGGER tools on Windows that may lock the probe, re-run "
            "`usbipd attach --wsl`, and ensure only one devcontainer is using it."
        )
    if probe_kind == PROBE_MCU_LINK:
        return (
            "MCU-Link connected but could not reach the EA3000 target over SWD. "
            "Check EA3000M-915-DK power, the 10-pin cable on J4 "
            "(SWDIO/SWCLK/GND/RESET), leave MCU-Link Pro target power off, "
            "and try --swd-speed 500."
        )
    return (
        "J-Link connected but could not reach the EA3000 target over SWD. "
        "Check EA3000M-915-DK power, SWD wiring (SWDIO/SWCLK/GND/RESET), and try --swd-speed 500."
    )


class PyOcdTarget:
    """Thin adapter matching the surface used by swd_helper, trace, and run-ram."""

    BKPT_INSTR = 0xBE27

    def __init__(self) -> None:
        self._session = None
        self._target = None
        self._opened = False
        self.probe_kind = PROBE_JLINK

    @property
    def target(self):
        if self._target is None:
            raise RuntimeError("pyOCD session is not open")
        return self._target

    def open_target(
        self,
        *,
        probe_kind: str,
        serial_number: str | None = None,
        speed_khz: int = 1000,
        reset_target: bool = True,
        halt: bool = True,
        core_type: str = "device = Cortex-M0+",
    ) -> None:
        del core_type  # J-Link open_target takes this; pyOCD uses a generic Cortex-M.
        if self._opened:
            raise RuntimeError("pyOCD session is already open")
        pyocd_exceptions, session_cls = _pyocd()
        self.probe_kind = probe_kind
        probe = _select_probe(probe_kind, serial_number)
        if not reset_target:
            connect_mode = "attach"
        elif probe_kind == PROBE_MCU_LINK:
            # EA3000 does not ACK SWD while NRST is held low; pulse reset first
            # (wakes deep sleep too) instead of holding NRST during DP init.
            connect_mode = "pre-reset"
        else:
            connect_mode = "under-reset"

        options = {
            "connect_mode": connect_mode,
            "auto_unlock": False,
            "warning.cortex_m_default": False,
            "frequency": speed_khz * 1000,
        }
        if probe_kind == PROBE_JLINK:
            options["jlink.non_interactive"] = True
        session = session_cls(probe, options=options)
        try:
            session.open()
        except Exception as exc:
            _release_probe(session, probe)
            raise RuntimeError(_format_open_error(exc, probe_kind)) from exc
        self._session = session
        self._target = session.target
        self._opened = True
        if halt:
            try:
                self.Halt()
            except Exception as exc:
                self.close_target()
                if isinstance(exc, pyocd_exceptions.ProbeError) or not isinstance(exc, RuntimeError):
                    raise RuntimeError(_format_open_error(exc, probe_kind)) from exc
                raise

    def close_target(self) -> None:
        session = self._session
        opened = self._opened
        self._opened = False
        self._target = None
        self._session = None
        if session is not None:
            _safe_close(session, opened)

    def read_memory(self, address: int) -> int:
        try:
            return int(self.target.read_memory(address))
        except RuntimeError:
            raise
        except Exception as exc:
            raise RuntimeError(f"SWD read failed @0x{address:08X}: {exc}") from exc

    def write_memory(self, address: int, data: int) -> None:
        try:
            self.target.write_memory(address, data)
        except Exception as exc:
            raise RuntimeError(f"SWD write failed @0x{address:08X}: {exc}") from exc

    def write_block(self, address: int, num_bytes: int, data: bytes, access_width: int = 0) -> int:
        del access_width
        try:
            self.target.write_memory_block8(address, data)
        except Exception:
            return -1
        return num_bytes

    def read_block(self, address: int, num_bytes: int, access_width: int = 0) -> tuple[int, bytes]:
        del access_width
        try:
            data = bytes(self.target.read_memory_block8(address, num_bytes))
        except Exception as exc:
            raise RuntimeError(f"SWD read failed @0x{address:08X}: {exc}") from exc
        return len(data), data

    def WriteU32(self, address: int, data: int) -> None:
        self.write_memory(address, data)

    def Reset(self) -> None:
        self.target.reset()

    def Halt(self) -> None:
        self.target.halt()

    def Go(self) -> None:
        self.target.resume()

    def Step(self) -> None:
        self.target.step()

    def set_sp_pc(self, sp: int, entry: int) -> int:
        try:
            self.target.write_core_register("sp", sp & 0xFFFFFFFF)
            self.target.write_core_register("pc", entry & 0xFFFFFFFF)
        except Exception:
            return -1
        return 0

    def reset_and_halt_sw_emulated(self) -> None:
        self.target.reset_and_halt(reset_type=_sw_emulated_reset_type(self.target))

    def wait_for_halt(self, timeout_s: float) -> bool:
        end = time.time() + timeout_s
        while time.time() < end:
            if self.target.is_halted():
                return True
            time.sleep(0.05)
        return self.target.is_halted()


def _safe_close(session, opened: bool) -> None:
    if not opened:
        return
    try:
        if session.is_open:
            session.close()
    except Exception:
        pass


def _release_probe(session, probe) -> None:
    """Ensure NRST is released and the probe handle is closed after a failed open."""
    _safe_close(session, True)
    try:
        if probe.is_open:
            try:
                probe.assert_reset(False)
            except Exception:
                pass
            probe.close()
    except Exception:
        pass


@contextmanager
def open_ea3000_target(
    *,
    serial_number: str | None = None,
    swd_speed_khz: int = 1000,
    probe_kind: str = PROBE_JLINK,
) -> Iterator[PyOcdTarget]:
    target = PyOcdTarget()
    try:
        target.open_target(
            probe_kind=probe_kind,
            serial_number=serial_number,
            speed_khz=swd_speed_khz,
            reset_target=True,
            halt=True,
        )
        yield target
    finally:
        target.close_target()
