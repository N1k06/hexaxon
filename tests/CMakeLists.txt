# Each test binary links only the library it tests, so a forbidden dependency fails to build.
add_executable(core_tests core/hex_test.cpp)
target_link_libraries(core_tests PRIVATE core doctest::doctest_with_main hexaxon_warnings)
add_test(NAME core COMMAND core_tests)

add_executable(app_tests app/window_title_test.cpp)
target_link_libraries(app_tests PRIVATE app doctest::doctest_with_main hexaxon_warnings)
add_test(NAME app COMMAND app_tests)
