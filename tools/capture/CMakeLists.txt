# The x64 capture helper (src/capture) and its test. Built on its own
# (build.cmd).
cmake_minimum_required(VERSION 3.25)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  project(multiverse_capture LANGUAGES CXX)
  set(CMAKE_CXX_STANDARD 20)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_EXTENSIONS OFF)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
  add_compile_options(/W4 /WX /permissive- /utf-8 /EHsc)
  add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX)
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(SOURCE_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../src)
set(BRIDGE_SOURCES ${SOURCE_ROOT}/bridge/channel.cc
                   ${SOURCE_ROOT}/bridge/shared_region.cc)

add_executable(multiverse_capture
  ${SOURCE_ROOT}/capture/capture_main.cc
  ${SOURCE_ROOT}/capture/hdr/display.cc
  ${SOURCE_ROOT}/capture/hdr/tone_map.cc
  ${SOURCE_ROOT}/capture/publisher.cc
  ${SOURCE_ROOT}/capture/scaler.cc
  ${SOURCE_ROOT}/capture/target.cc
  ${SOURCE_ROOT}/capture/window_capture.cc
  ${BRIDGE_SOURCES}
)
target_include_directories(multiverse_capture PRIVATE ${SOURCE_ROOT})
target_link_libraries(multiverse_capture PRIVATE d3d11 d3dcompiler dxgi dwmapi
                      windowsapp)

add_executable(capture_test
  capture_test.cc
  target_window.cc
  tone_map_test.cc
  ${SOURCE_ROOT}/capture/hdr/tone_map.cc
  ${BRIDGE_SOURCES}
)
target_include_directories(capture_test PRIVATE
                           ${SOURCE_ROOT} ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(capture_test PRIVATE d3d11 d3dcompiler winmm
                      windowsapp)
