# Copyright (c) 2026 Everactive, Inc. All rights reserved.
# EA3000 SDK — ARM Cortex-M0+ cross toolchain (Gen3 / EA3000M-915-DK).
# Used by the devcontainer and customer example builds.

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

if(NOT DEFINED EA3000_SDK_ROOT)
  get_filename_component(EA3000_SDK_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
endif()

if(DEFINED ENV{EA3000_TOOLCHAIN_PATH})
  set(_TOOL_PREFIX "$ENV{EA3000_TOOLCHAIN_PATH}")
elseif(EXISTS "/usr/share/gcc-arm-none-eabi-10-2020-q4-major/bin/arm-none-eabi-gcc")
  set(_TOOL_PREFIX "/usr/share/gcc-arm-none-eabi-10-2020-q4-major/bin/")
else()
  set(_TOOL_PREFIX "")
endif()

set(CMAKE_C_COMPILER   "${_TOOL_PREFIX}arm-none-eabi-gcc")
set(CMAKE_CXX_COMPILER "${_TOOL_PREFIX}arm-none-eabi-g++")
set(CMAKE_ASM_COMPILER "${_TOOL_PREFIX}arm-none-eabi-gcc")
set(CMAKE_OBJCOPY      "${_TOOL_PREFIX}arm-none-eabi-objcopy")
set(CMAKE_OBJDUMP      "${_TOOL_PREFIX}arm-none-eabi-objdump")
set(CMAKE_SIZE         "${_TOOL_PREFIX}arm-none-eabi-size")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Use space-separated strings (not CMake lists) so flags are not split on ';'.
set(_SB_CPU "-mcpu=cortex-m0plus -mthumb")
set(_SB_COMMON "${_SB_CPU} -fmessage-length=0 -fsigned-char -ffunction-sections -fdata-sections -ffreestanding -Wall -Wextra -Wno-unused-parameter -MP -MMD -DARM_MATH_CM0PLUS -DOS_INCLUDE_STARTUP_GUARD_CHECKS=0")
set(_SB_CXX "${_SB_COMMON} -fno-exceptions -fno-rtti -fno-use-cxa-atexit -fno-threadsafe-statics -fno-unwind-tables -fno-asynchronous-unwind-tables")
set(_SB_C "${_SB_COMMON} -std=gnu17")
set(_SB_LINK "${_SB_CPU} -nostartfiles --specs=nano.specs -Wl,--gc-sections -Wl,--print-memory-usage")

# Use *_INIT so flags are not duplicated on re-configure (CMake appends INIT once).
set(CMAKE_C_FLAGS_INIT "${_SB_C}")
set(CMAKE_CXX_FLAGS_INIT "${_SB_CXX}")
set(CMAKE_ASM_FLAGS_INIT "${_SB_COMMON}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "${_SB_LINK}")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
