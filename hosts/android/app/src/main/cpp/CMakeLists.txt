cmake_minimum_required(VERSION 3.22)
project(quendor_android LANGUAGES CXX)

# Same quendor-core the Linux host links. This directory is display and
# file I/O only.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT QUENDOR_ROOT)
  get_filename_component(QUENDOR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../.." ABSOLUTE)
endif()

add_subdirectory("${QUENDOR_ROOT}/core" "${CMAKE_CURRENT_BINARY_DIR}/quendor-core")

add_library(quendor_jni SHARED
  android_host.cpp
  jni_bridge.cpp
)

target_link_libraries(quendor_jni PRIVATE quendor::core log)

target_compile_options(quendor_core PRIVATE -fexceptions -frtti)
target_compile_options(quendor_jni PRIVATE -fexceptions -frtti -Wall -Wextra -Werror)
# Pixel-class devices require 16 KiB ELF alignment. NDK r28 does this by
# default; the flag keeps the requirement visible.
target_link_options(quendor_jni PRIVATE "-Wl,-z,max-page-size=16384")
