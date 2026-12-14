#!/usr/bin/env bash
# Copyright (c) 2026 Everactive, Inc. All rights reserved.
# Flash a hello_* example to EA3000M-915-DK over SWD (J-Link by default, or MCU-Link).
# BUILD_TYPE=Release (default) | Debug
set -euo pipefail

if [[ $# -lt 1 ]]; then
  echo "Usage: BUILD_TYPE=Release|Debug $0 <hello_target> [--probe auto|jlink|mcu-link] [--serial-number N] [--swd-speed KHZ]" >&2
  echo "Example: $0 hello_led" >&2
  echo "Example: BUILD_TYPE=Debug $0 hello_wakeup" >&2
  exit 1
fi

TARGET="$1"
shift

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_TYPE="${BUILD_TYPE:-Release}"
BUILD="${ROOT}/build/arm-examples"
if [[ "${BUILD_TYPE}" == "Debug" ]]; then
  BUILD="${ROOT}/build/arm-examples-debug"
  echo "ERROR: Debug hellos are RAM-linked for SWD stepping (soft breakpoints)." >&2
  echo "  Build:  BUILD_TYPE=Debug ./scripts/build_examples.sh" >&2
  echo "  Debug:  F5 → hello_* (Debug SWD)  — GDB loads the ELF into RAM." >&2
  echo "  Do not program-boot a Debug ELF to eFlash; use Release for that." >&2
  exit 1
fi
IMAGE="${BUILD}/examples/${TARGET}/${TARGET}_crc32.bin"

export PATH="/usr/share/gcc-arm-none-eabi-10-2020-q4-major/bin:${PATH}"

echo "Building ${TARGET} (${BUILD_TYPE})..."
cmake -B "${BUILD}" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="${ROOT}/cmake/Ea3000ArmToolchain.cmake" \
  -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" \
  -DEA3000_SDK_BUILD_PRIVATE_LIBS=OFF \
  -DEA3000_SDK_BUILD_EXAMPLES=ON
cmake --build "${BUILD}" --target "${TARGET}"

if [[ ! -f "${IMAGE}" ]]; then
  echo "Missing ${IMAGE} after build." >&2
  exit 1
fi

if ! command -v ea3000-flash >/dev/null 2>&1; then
  echo "ea3000-flash not found. Reopen the devcontainer or run:" >&2
  echo "  pip install -e packages/ea3000-flash" >&2
  exit 1
fi

exec ea3000-flash program-boot "${IMAGE}" "$@"
