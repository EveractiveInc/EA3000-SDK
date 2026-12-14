# Copyright (c) 2026 Everactive, Inc. All rights reserved.
"""Locate the SEGGER J-Link shared library."""

from __future__ import annotations

import glob
import os
import platform
from pathlib import Path


def find_libjlinkarm(explicit: str | None = None) -> str:
    """Return path to libjlinkarm.so/.dylib, or raise FileNotFoundError."""
    if explicit:
        if os.path.isfile(explicit):
            return explicit
        raise FileNotFoundError(f"J-Link library not found: {explicit}")

    env = os.environ.get("JLINK_LIB") or os.environ.get("EA3000_JLINK_LIB")
    if env and os.path.isfile(env):
        return env

    if platform.system() == "Darwin":
        candidates = ["/Applications/SEGGER/JLink/libjlinkarm.dylib"]
    else:
        candidates = [
            "/opt/SEGGER/JLink/libjlinkarm.so",
            "/usr/lib/libjlinkarm.so",
            "/usr/local/lib/libjlinkarm.so",
        ]
        candidates.extend(sorted(glob.glob("/opt/SEGGER/JLink_V*/libjlinkarm.so"), reverse=True))

    for path in candidates:
        if os.path.isfile(path):
            return path

    raise FileNotFoundError(
        "SEGGER J-Link library not found. Install J-Link software or set JLINK_LIB to "
        "libjlinkarm.so. In the EA3000 SDK devcontainer, rebuild the image "
        "(Dev Containers: Rebuild Container) so the Dockerfile J-Link install step runs."
    )
