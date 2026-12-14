#!/usr/bin/env python3
# Copyright (c) 2026 Everactive, Inc. All rights reserved.
"""Wrapper around `pyocd` for cortex-debug.

pyOCD 0.45+ logs "GDB server listening on port ...", while cortex-debug 1.13
matches "GDB server started (at|on) port". Stream pyOCD output and translate
that line so cortex-debug detects server startup instead of timing out.
"""

from __future__ import annotations

import signal
import subprocess
import sys


def main() -> int:
    proc = subprocess.Popen(
        ["pyocd", *sys.argv[1:]],
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        bufsize=1,
    )

    def _forward(signum: int, _frame) -> None:
        if proc.poll() is None:
            proc.send_signal(signum)

    signal.signal(signal.SIGINT, _forward)
    signal.signal(signal.SIGTERM, _forward)

    assert proc.stdout is not None
    try:
        for line in proc.stdout:
            if "GDB server listening on port" in line:
                line = line.replace(
                    "GDB server listening on port",
                    "GDB server started on port",
                )
            sys.stdout.write(line)
            sys.stdout.flush()
    finally:
        proc.wait()
    return proc.returncode


if __name__ == "__main__":
    raise SystemExit(main())
