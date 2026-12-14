# Copyright (c) 2026 Everactive, Inc. All rights reserved.
cmake_minimum_required(VERSION 3.16)
project(ea3000_sdk LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(EA3000_SDK_BUILD_EXAMPLES "Build EA3000M-915-DK hello-world examples" ON)

if(NOT CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Ea3000ArmToolchain.cmake"
      CACHE FILEPATH "EA3000 ARM toolchain")
endif()

if(CMAKE_CROSSCOMPILING)
  set(EA3000_SDK_ARM_BUILD ON)
else()
  message(FATAL_ERROR "Configure with -DCMAKE_TOOLCHAIN_FILE=cmake/Ea3000ArmToolchain.cmake")
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(Ea3000SdkImported)

if(EA3000_SDK_BUILD_EXAMPLES)
  include(Ea3000SdkExample)
  add_subdirectory(examples/hello_led)
  add_subdirectory(examples/hello_button)
  add_subdirectory(examples/hello_bme)
  add_subdirectory(examples/hello_wakeup)
  add_subdirectory(examples/hello_low_power)
endif()
