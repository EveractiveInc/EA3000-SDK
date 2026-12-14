#!/usr/bin/env bash
# Copyright (c) 2026 Everactive, Inc. All rights reserved.
# Public SDK: build all hello_* examples using prebuilt lib/*.a (no embedded checkout).
# BUILD_TYPE=Release (default) | Debug  — Debug enables symbols + TRACE_ENABLED.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_TYPE="${BUILD_TYPE:-Release}"
BUILD="${ROOT}/build/arm-examples"
if [[ "${BUILD_TYPE}" == "Debug" ]]; then
  BUILD="${ROOT}/build/arm-examples-debug"
fi

export PATH="/usr/share/gcc-arm-none-eabi-10-2020-q4-major/bin:${PATH}"

TOOLCHAIN="${ROOT}/cmake/Ea3000ArmToolchain.cmake"
# CMake records the toolchain on first configure and will not replace it.
CACHE="${BUILD}/CMakeCache.txt"
if [[ -f "${CACHE}" ]] && ! grep -q -F "CMAKE_TOOLCHAIN_FILE:UNINITIALIZED=${TOOLCHAIN}" "${CACHE}"; then
  echo "Removing ${BUILD}: CMake cache toolchain does not match ${TOOLCHAIN}"
  rm -rf "${BUILD}"
fi

# Always use imported prebuilt archives — never rebuild/overwrite lib/*.a here.
cmake -B "${BUILD}" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="${TOOLCHAIN}" \
  -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" \
  -DEA3000_SDK_BUILD_PRIVATE_LIBS=OFF \
  -DEA3000_SDK_BUILD_EXAMPLES=ON

cmake --build "${BUILD}" --target hello_led hello_button hello_bme hello_wakeup hello_low_power
echo "Built (${BUILD_TYPE}):"
find "${BUILD}" \( -name 'hello_*.bin' -o -name 'hello_*_crc32.bin' -o -name 'hello_*' -type f \) \
  | sort | head -40
