# Copyright (c) 2026 Everactive, Inc. All rights reserved.
# Helpers for EA3000M-915-DK hello-world ARM example executables.

function(ea3000_sdk_bsp_sources out_var)
  set(_root "${CMAKE_SOURCE_DIR}")
  set(_sources
    ${_root}/bsp/gen3/startup_gen3.c
    ${_root}/bsp/gen3/system_gen3.c
    ${_root}/bsp/gen3/initialize_hardware_sdk.c
    ${_root}/bsp/gen3/ram_vectors_sdk.cpp
    ${_root}/bsp/gen3/ea3000m_915_dk_power.cpp
    ${_root}/bsp/trace/trace.c
    ${_root}/bsp/code_descriptor_stub.cpp
    ${_root}/bsp/newlib/_startup.c
    ${_root}/bsp/newlib/_exit.c
    ${_root}/bsp/newlib/_syscalls.c
    ${_root}/bsp/newlib/_sbrk.c
    ${_root}/bsp/newlib/_cxx_sdk.cpp
  )
  set(${out_var} "${_sources}" PARENT_SCOPE)
endfunction()

function(ea3000_sdk_add_arm_example target)
  set(options FLASH_TRACE)
  set(oneValueArgs "")
  set(multiValueArgs LINK_LIBS)
  cmake_parse_arguments(SDK_EX "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

  if(NOT SDK_EX_LINK_LIBS)
    set(SDK_EX_LINK_LIBS ea3000::soc)
  endif()

  ea3000_sdk_bsp_sources(_bsp_sources)

  add_executable(${target} ${SDK_EX_UNPARSED_ARGUMENTS} ${_bsp_sources})

  target_include_directories(${target} PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/devices
    ${CMAKE_SOURCE_DIR}/bsp/cmsis/Include
    ${CMAKE_SOURCE_DIR}/bsp/trace
  )

  target_compile_definitions(${target} PRIVATE
    ENABLE_EVERNET_PRINTS=false
    SMALL_ROM_FOOTPRINT_CRC=0
  )

  # Debug: symbols + SWD ring-buffer trace, RAM-linked for soft breakpoints.
  # Release: size-optimized flash image for program-boot.
  # FLASH_TRACE: flash-linked Release image that still fills the SWD ring buffer.
  # Debug ignores FLASH_TRACE and stays RAM-linked.
  if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_options(${target} PRIVATE -Og -g3)
    target_compile_definitions(${target} PRIVATE DEBUG TRACE_ENABLED=1)
    set(_ld_script "${CMAKE_SOURCE_DIR}/bsp/gen3/ea3000m_915_dk_ram_debug.ld")
  else()
    target_compile_options(${target} PRIVATE -Os)
    if(SDK_EX_FLASH_TRACE)
      target_compile_definitions(${target} PRIVATE NDEBUG TRACE_ENABLED=1)
    else()
      target_compile_definitions(${target} PRIVATE NDEBUG TRACE_ENABLED=0)
    endif()
    set(_ld_script "${CMAKE_SOURCE_DIR}/bsp/gen3/ea3000m_915_dk_flash.ld")
  endif()

  target_link_libraries(${target} PRIVATE ${SDK_EX_LINK_LIBS})

  target_link_options(${target} PRIVATE "-T${_ld_script}")

  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary --remove-section=.ARM.exidx
            $<TARGET_FILE:${target}>
            $<TARGET_FILE_DIR:${target}>/${target}.bin
    COMMENT "Creating ${target}.bin"
  )

  find_program(EA3000_SIGN_EXECUTABLE ea3000-sign)
  if(EA3000_SIGN_EXECUTABLE)
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND ${EA3000_SIGN_EXECUTABLE}
              --in $<TARGET_FILE_DIR:${target}>/${target}.bin
              --out $<TARGET_FILE_DIR:${target}>/${target}_crc32.bin
      COMMENT "Creating ${target}_crc32.bin"
    )
  else()
    message(WARNING "ea3000-sign not found; ${target}_crc32.bin will not be generated")
  endif()
endfunction()
