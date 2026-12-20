add_executable(quendor_tests
  test_main.cpp
  fixture_v3.cpp
  test_v4_structures.cpp
  test_v5_structures.cpp
  test_v5_opcodes.cpp
  fixture_v4.cpp
  test_v4_opcodes.cpp
  test_tui_screen.cpp
  test_android_host.cpp
  test_session.cpp
  test_loader_length.cpp
  fixture_blorb.cpp
  test_blorb.cpp
  test_story_package.cpp
  test_sound.cpp
  ${CMAKE_SOURCE_DIR}/hosts/android/app/src/main/cpp/android_host.cpp
)

target_link_libraries(quendor_tests PRIVATE quendor::core)
target_include_directories(quendor_tests PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/hosts/linux-tui
  ${CMAKE_SOURCE_DIR}/hosts/android/app/src/main/cpp)

if(TARGET quendor_tui)
  target_compile_definitions(quendor_tests PRIVATE "QUENDOR_TUI_PATH=\"$<TARGET_FILE:quendor_tui>\"")
  add_dependencies(quendor_tests quendor_tui)
endif()

add_test(NAME quendor_tests COMMAND quendor_tests)
