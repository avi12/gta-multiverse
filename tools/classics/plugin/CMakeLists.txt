# multiverse_remix.asi: the in-game half of the GTA III / Vice City RTX setup.
cmake_minimum_required(VERSION 3.25)
project(multiverse_remix LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")

add_library(multiverse_remix SHARED entry.cc live_config.cc log.cc remix_api.cc test_mode.cc)
set_target_properties(multiverse_remix PROPERTIES PREFIX "" SUFFIX ".asi")
# The repository's own cast helpers.
target_include_directories(multiverse_remix PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../../src")
target_compile_options(multiverse_remix PRIVATE /W4 /WX /permissive-)
target_compile_definitions(multiverse_remix PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(multiverse_remix PRIVATE ole32 user32)
