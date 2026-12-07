cmake_minimum_required(VERSION 3.16)
project(quendor VERSION 0.3.0 LANGUAGES CXX)

# Quendor: portable Z-machine core + thin hosts.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(QUENDOR_BUILD_LINUX_TUI "Build Linux TUI / headless host" ON)
option(QUENDOR_BUILD_TESTS "Build CTest unit/smoke tests" ON)
option(QUENDOR_ENABLE_SANITIZERS "Enable ASan/UBSan (Debug)" OFF)

if(QUENDOR_ENABLE_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
  # Some generators drop directory link options; force the runtime onto all targets.
  link_libraries(-fsanitize=address,undefined)
endif()

add_subdirectory(core)

if(QUENDOR_BUILD_LINUX_TUI)
  add_subdirectory(hosts/linux-tui)
endif()

if(QUENDOR_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
