# The frame bridge and its two-process test. Built on its own for x86 and x64
# (run.cmd); the root project adds it so lint sees its sources.
cmake_minimum_required(VERSION 3.25)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  project(bridge_test LANGUAGES CXX)
  set(CMAKE_CXX_STANDARD 20)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_EXTENSIONS OFF)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
  add_compile_options(/W4 /WX /permissive- /utf-8 /EHsc)
  add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX)
endif()

set(BRIDGE_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../src)
add_library(multiverse_bridge STATIC
  ${BRIDGE_ROOT}/bridge/channel.cc
  ${BRIDGE_ROOT}/bridge/d3d12_transfer.cc
  ${BRIDGE_ROOT}/bridge/d3d9_transfer.cc
  ${BRIDGE_ROOT}/bridge/shared_region.cc
)
target_include_directories(multiverse_bridge PUBLIC ${BRIDGE_ROOT})
target_link_libraries(multiverse_bridge PUBLIC d3d9 d3d12)

add_executable(bridge_test
  bridge_test.cc
  host_role.cc
  peer_role.cc
  report.cc
  stress.cc
)
target_include_directories(bridge_test PRIVATE
                           ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(bridge_test PRIVATE multiverse_bridge)
