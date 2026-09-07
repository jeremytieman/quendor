cmake_minimum_required(VERSION 3.16)
project(quendor VERSION 0.0.0 LANGUAGES CXX)

# Quendor: portable Z-machine core + thin hosts.
# Language: C++17 (locked for P0; bump only via decision log).
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(QUENDOR_BUILD_LINUX_TUI "Build Linux TUI host stub" ON)
option(QUENDOR_ENABLE_SANITIZERS "Enable ASan/UBSan (Debug)" OFF)

if(QUENDOR_ENABLE_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

add_subdirectory(core)

if(QUENDOR_BUILD_LINUX_TUI)
  add_subdirectory(hosts/linux-tui)
endif()
