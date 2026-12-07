add_executable(quendor_tui
  main.cpp
)

target_link_libraries(quendor_tui PRIVATE quendor::core)

set_target_properties(quendor_tui PROPERTIES OUTPUT_NAME quendor)
