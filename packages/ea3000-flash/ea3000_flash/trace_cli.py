# Copyright (c) 2026 Everactive, Inc. All rights reserved.
"""Live SWD poll of the EA3000M-915-DK `_trace` ring buffer (Gen3 layout)."""

from __future__ import annotations

import argparse
import struct
import sys
import time
from datetime import datetime
from pathlib import Path

from ea3000_flash.jlink import JLinkARM
from ea3000_flash.probe_select import PROBE_MCU_LINK, add_probe_arguments

TRACE_MAGIC = 0x12345678
RECORD_MAGIC = 0x1959
TRACE_OVERFLOW = 1
DESC_WORDS = 6
NVECTORS = 128  # 512 bytes / 4
VECTOR_BASES = (
    0x70000000,  # Flash-linked RAM vector table / RAM-debug image base
    0x70007000,  # RAM-debug .data / .isr_vector_ram (ea3000m_915_dk_ram_debug.ld)
    0x00000000,  # When M0_ALIAS maps RAM to 0
)

VTOR_ADDR = 0xE000ED08


def _read_u32s(jlink: JLinkARM, addr: int, count: int) -> list[int]:
    if count <= 0:
        return []
    nbytes = count * 4
    rc, data = jlink.read_block(addr, nbytes, 0)
    if rc < 0 or len(data) < nbytes:
        raise RuntimeError(f"SWD read failed @0x{addr:08X} ({rc})")
    return list(struct.unpack(f"<{count}I", data))


def _write_u32(jlink: JLinkARM, addr: int, value: int) -> None:
    jlink.write_memory(addr, value)


def _scan_for_trace_desc(vectors: list[int]) -> int | None:
    for j in range(0, len(vectors) - 2):
        if vectors[j] == 0x99999999 and vectors[j + 2] == 0x88888888:
            return vectors[j + 1]
    return None


def _find_trace_desc(jlink: JLinkARM) -> int:
    bases: list[int] = []
    try:
        vtor = jlink.read_memory(VTOR_ADDR) & ~0x7F
        if vtor:
            bases.append(vtor)
    except Exception:
        pass
    for b in VECTOR_BASES:
        if b not in bases:
            bases.append(b)

    for base in bases:
        try:
            vectors = _read_u32s(jlink, base, NVECTORS)
        except RuntimeError:
            continue
        found = _scan_for_trace_desc(vectors)
        if found:
            return found
    raise RuntimeError(
        "Trace markers (0x99999999 / 0x88888888) not found (checked VTOR and "
        "0x70000000 / 0x70007000 / 0x00000000). Load with "
        "`ea3000-flash trace --run-ram <elf>` (Debug, TRACE_ENABLED=1) and "
        "ensure no other tool holds the J-Link."
    )


def _format_record(fmt: str, args: list[int]) -> str:
    """Apply a subset of printf conversions used by SDK trace_log formats."""
    out: list[str] = []
    arg_i = 0
    i = 0
    while i < len(fmt):
        if fmt[i] == "%" and i + 1 < len(fmt):
            spec = fmt[i + 1]
            if spec == "%":
                out.append("%")
                i += 2
                continue
            if arg_i >= len(args):
                out.append(fmt[i:])
                break
            val = args[arg_i]
            arg_i += 1
            if spec in "di":
                if val >= 0x80000000:
                    val -= 0x100000000
                out.append(str(val))
            elif spec == "u":
                out.append(str(val & 0xFFFFFFFF))
            elif spec in "xX":
                out.append(format(val & 0xFFFFFFFF, "x" if spec == "x" else "X"))
            else:
                out.append(str(val))
            i += 2
            continue
        out.append(fmt[i])
        i += 1
    return "".join(out)


def run_trace(
    *,
    serial_number: int | None,
    swd_speed: int,
    poll_hz: float,
    jlink_lib: str | None,
    run_elf: Path | None = None,
) -> int:
    print(
        "Note: stop cortex-debug / JLinkGDBServer before tracing "
        "(only one client can own the probe).",
        flush=True,
    )
    jlink = JLinkARM(jlink_lib)

    if run_elf is not None:
        # Load then poll without releasing the probe mid-flight. A bare
        # `run-ram` that closes immediately after Go can leave SRAM unreadable
        # for a follow-up `trace`; once the image is running, Ctrl+C and a
        # plain `trace` reconnect usually works.
        from ea3000_flash.run_ram import load_ram_image

        try:
            load_ram_image(
                jlink,
                run_elf,
                serial_number=serial_number,
                swd_speed=swd_speed,
                close_when_done=False,
            )
        except Exception as exc:
            print(f"J-Link run-ram failed: {exc}", file=sys.stderr, flush=True)
            return 1
        return _poll_trace(jlink, poll_hz, bringup_sram=False)

    try:
        jlink.open_target(
            speed_khz=swd_speed,
            reset_target=False,
            serial_number=serial_number,
            halt=False,
        )
    except Exception as exc:
        print(
            f"J-Link open failed: {exc}\n"
            "If a debug session is active, stop it first. If the RAM Debug "
            "image is not loaded yet: ea3000-flash trace --run-ram <elf>",
            file=sys.stderr,
            flush=True,
        )
        return 1
    return _poll_trace(jlink, poll_hz, bringup_sram=True)


def run_trace_mculink(
    *,
    serial_number: str | None,
    swd_speed: int,
    poll_hz: float,
    run_elf: Path | None = None,
) -> int:
    """Poll the trace buffer through pyOCD. Does not open libjlinkarm."""
    from ea3000_flash.pyocd_target import PyOcdTarget

    print(
        "Note: stop any debug session before tracing "
        "(only one client can own the MCU-Link).",
        flush=True,
    )
    session = PyOcdTarget()
    if run_elf is not None:
        from ea3000_flash.run_ram import load_ram_image

        try:
            load_ram_image(
                session,
                run_elf,
                serial_number=serial_number,
                swd_speed=swd_speed,
                close_when_done=False,
                probe_kind=PROBE_MCU_LINK,
            )
        except Exception as exc:
            print(f"MCU-Link run-ram failed: {exc}", file=sys.stderr, flush=True)
            return 1
        return _poll_trace(session, poll_hz, bringup_sram=False)

    try:
        session.open_target(
            probe_kind=PROBE_MCU_LINK,
            serial_number=serial_number,
            speed_khz=swd_speed,
            reset_target=False,
            halt=False,
        )
    except Exception as exc:
        print(
            f"MCU-Link open failed: {exc}\n"
            "If a debug session is active, stop it first. If the RAM Debug "
            "image is not loaded yet: ea3000-flash trace --run-ram <elf>",
            file=sys.stderr,
            flush=True,
        )
        return 1
    return _poll_trace(session, poll_hz, bringup_sram=True)


def _poll_trace(jlink, poll_hz: float, *, bringup_sram: bool) -> int:
    if bringup_sram:
        try:
            _write_u32(jlink, 0x40004028, 0xFFFFFFFF)
            _write_u32(jlink, 0x4000402C, 0xFFFFFFFF)
        except Exception as exc:
            print(f"SRAM bring-up failed: {exc}", file=sys.stderr, flush=True)
            jlink.close_target()
            return 1

    try:
        desc = _find_trace_desc(jlink)
        print(f"Trace descriptor @ 0x{desc:08X}", flush=True)

        interval = 1.0 / max(poll_hz, 1.0)
        fail_streak = 0
        saw_magic = False
        announced_wait = False

        while True:
            try:
                data = _read_u32s(jlink, desc, DESC_WORDS)
                head, tail, reset, magic, size, buffer_addr = data
                if magic != TRACE_MAGIC:
                    if not announced_wait:
                        if saw_magic:
                            print(
                                "SWD unreadable (deep sleep?) — waiting for wake…",
                                flush=True,
                            )
                        else:
                            print(
                                f"Waiting for trace_init (magic=0x{magic:08X})…",
                                flush=True,
                            )
                        announced_wait = True
                    time.sleep(interval)
                    continue

                saw_magic = True
                announced_wait = False

                if reset == 1:
                    _write_u32(jlink, desc + 8, 2)  # ack: enable continuous logging
                    print("--- RESET DETECTED (trace enabled) ---", flush=True)
                    fail_streak = 0
                    time.sleep(interval)
                    continue

                if head == tail:
                    time.sleep(interval)
                    continue

                mask = size - 1
                hm = head & mask
                tm = tail & mask
                nm = (tail - head) & mask
                local = [0] * size

                if (tail & ~mask) == (head & ~mask):
                    chunk = _read_u32s(jlink, buffer_addr + hm * 4, nm)
                    for i, w in enumerate(chunk):
                        local[(hm + i) & mask] = w
                else:
                    first_n = size - hm
                    chunk1 = _read_u32s(jlink, buffer_addr + hm * 4, first_n)
                    for i, w in enumerate(chunk1):
                        local[(hm + i) & mask] = w
                    if tm:
                        chunk2 = _read_u32s(jlink, buffer_addr, tm)
                        for i, w in enumerate(chunk2):
                            local[i] = w

                _write_u32(jlink, desc, tail)  # advance head

                h = head
                ts = datetime.now().strftime("%H:%M:%S")
                while h != tail:
                    hdr = local[h & mask]
                    h += 1
                    length = hdr & 0xFF
                    nargs = (hdr >> 8) & 0xF
                    typ = (hdr >> 12) & 0xF
                    magic_r = (hdr >> 16) & 0xFFFF
                    if magic_r != RECORD_MAGIC or length > 64 or nargs > 4:
                        print(f"{ts} bad record 0x{hdr:08X}", flush=True)
                        break

                    # Reconstruct fmt bytes across word wraps
                    fmt_bytes = bytearray()
                    words_left = (length + 3) // 4
                    byte_off = 0
                    while words_left:
                        word = local[h & mask]
                        h += 1
                        words_left -= 1
                        for b in struct.pack("<I", word):
                            if byte_off < length:
                                fmt_bytes.append(b)
                                byte_off += 1
                    fmt = fmt_bytes.decode("ascii", errors="replace")

                    args = []
                    for _ in range(nargs):
                        args.append(local[h & mask])
                        h += 1

                    if length == 0 and nargs == 0 and typ == TRACE_OVERFLOW:
                        line = "OVERFLOW"
                    else:
                        line = _format_record(fmt, args)
                    print(f"{ts} {line}", flush=True)

                fail_streak = 0
            except RuntimeError as exc:
                fail_streak += 1
                print(
                    f"SWD poll error (deep sleep?): {exc} — retry {fail_streak}",
                    file=sys.stderr,
                    flush=True,
                )
                time.sleep(min(1.0, interval * fail_streak))
                try:
                    jlink.Go()
                except Exception:
                    pass
    except KeyboardInterrupt:
        print("\nStopped.", flush=True)
        return 0
    except RuntimeError as exc:
        print(str(exc), file=sys.stderr, flush=True)
        return 1
    finally:
        jlink.close_target()
    return 0


def add_trace_parser(subparsers: argparse._SubParsersAction) -> None:
    p = subparsers.add_parser(
        "trace",
        help="Poll live SWD ring-buffer traces (optionally load Debug ELF first)",
    )
    p.add_argument(
        "--run-ram",
        type=Path,
        default=None,
        metavar="ELF",
        help="Load this RAM Debug ELF before tracing (use once after power-cycle "
        "or GDB; afterward plain 'trace' can reconnect)",
    )
    add_probe_arguments(p)
    p.add_argument("--swd-speed", type=int, default=1000)
    p.add_argument(
        "--poll-hz",
        type=float,
        default=20.0,
        help="Poll rate while the core is running (default 20 Hz)",
    )
    p.add_argument(
        "--jlinklib",
        default=None,
        help="Optional path to libjlinkarm (else JLINK_LIB / auto-detect)",
    )
