add_library(quendor_core
  src/version.cpp
  src/memory.cpp
  src/header.cpp
  src/loader.cpp
  src/blorb.cpp
  src/story_package.cpp
  src/aiff.cpp
  src/text.cpp
  src/dictionary.cpp
  src/dictionary_lex.cpp
  src/objects.cpp
  src/stack.cpp
  src/quetzal.cpp
  src/status.cpp
  src/decode.cpp
  src/vm_runtime.cpp
  src/vm_execute.cpp
  src/session.cpp
)

add_library(quendor::core ALIAS quendor_core)

target_include_directories(quendor_core
  PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>"
)

target_compile_features(quendor_core PUBLIC cxx_std_17)

# Hosts are adapters only — no OS UI code here.
