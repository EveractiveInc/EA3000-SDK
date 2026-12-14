# Copyright (c) 2026 Everactive, Inc. All rights reserved.
# Customer-facing CMake for a published EA3000 SDK tree.
# Prefer prebuilt lib/*.a; do not compile private upstream SOC sources here.

get_filename_component(_EA3000_SDK_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

if(NOT TARGET ea3000::soc)
  set(_SOC_A "${_EA3000_SDK_ROOT}/lib/libsoc_ea3000.a")
  set(_EV_A "${_EA3000_SDK_ROOT}/lib/libevernet_node.a")
  if(NOT EXISTS "${_SOC_A}")
    message(FATAL_ERROR
      "Missing prebuilt library ${_SOC_A}. "
      "Expected libsoc_ea3000.a from an SDK release.")
  endif()
  add_library(ea3000::soc STATIC IMPORTED GLOBAL)
  set_target_properties(ea3000::soc PROPERTIES
    IMPORTED_LOCATION "${_SOC_A}"
    INTERFACE_INCLUDE_DIRECTORIES "${_EA3000_SDK_ROOT}/include;${_EA3000_SDK_ROOT}/devices"
    INTERFACE_COMPILE_FEATURES cxx_std_17
  )
  # Evernet is not part of the 1.0 public SDK. The private tree may still
  # carry the archive so hello_evernet can link.
  if(EXISTS "${_EV_A}")
    add_library(ea3000::evernet_node STATIC IMPORTED GLOBAL)
    set_target_properties(ea3000::evernet_node PROPERTIES
      IMPORTED_LOCATION "${_EV_A}"
      INTERFACE_INCLUDE_DIRECTORIES "${_EA3000_SDK_ROOT}/include;${_EA3000_SDK_ROOT}/devices"
      INTERFACE_COMPILE_FEATURES cxx_std_17
      INTERFACE_LINK_LIBRARIES ea3000::soc
    )
  endif()
endif()
