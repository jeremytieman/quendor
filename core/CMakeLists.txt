add_library(quendor_core
  src/version.cpp
)

add_library(quendor::core ALIAS quendor_core)

target_include_directories(quendor_core
  PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>"
)

target_compile_features(quendor_core PUBLIC cxx_std_17)

# Placeholders for later P1+ sources (loader, decode, vm, …).
# Do not add host/OS UI code here — hosts are adapters only.
