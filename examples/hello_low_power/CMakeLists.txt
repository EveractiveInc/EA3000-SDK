# Copyright (c) 2026 Everactive, Inc. All rights reserved.
if(EA3000_SDK_ARM_BUILD)
  include(Ea3000SdkExample)
  ea3000_sdk_add_arm_example(hello_low_power main.cpp)
else()
  add_executable(hello_low_power main.cpp)
  target_include_directories(hello_low_power PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/devices
  )
  target_link_libraries(hello_low_power PRIVATE ea3000::soc)
endif()
