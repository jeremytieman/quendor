add_executable(quendor_tests
  test_main.cpp
  fixture_v3.cpp
)

target_link_libraries(quendor_tests PRIVATE quendor::core)
target_include_directories(quendor_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

add_test(NAME quendor_tests COMMAND quendor_tests)
