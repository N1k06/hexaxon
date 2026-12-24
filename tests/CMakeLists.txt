if(EMSCRIPTEN)
  # Tests run in Node and read the files of the repository.
  add_link_options(-sNODERAWFS=1 -sEXIT_RUNTIME=1)
endif()

# Each test binary links only the library it tests, so a forbidden dependency fails to build.
add_executable(core_tests
  core/hex_test.cpp
  core/circuit_test.cpp
  core/hxn_test.cpp
  core/simulator_test.cpp
  core/golden_test.cpp
  core/properties_test.cpp)
target_include_directories(core_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(core_tests PRIVATE HEXAXON_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_link_libraries(core_tests PRIVATE
  core nlohmann_json::nlohmann_json doctest::doctest_with_main hexaxon_warnings)
add_test(NAME core COMMAND core_tests)

add_executable(app_tests
  app/camera_test.cpp
  app/edit_test.cpp
  app/editing_test.cpp
  app/placing_test.cpp
  app/session_test.cpp
  app/state_test.cpp
  app/window_title_test.cpp)
target_include_directories(app_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(app_tests PRIVATE HEXAXON_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_link_libraries(app_tests PRIVATE app doctest::doctest_with_main hexaxon_warnings)
add_test(NAME app COMMAND app_tests)

# Slow with sanitizers: on its own it runs beside the others.
add_executable(composed_tests app/composed.cpp app/composed_test.cpp)
target_include_directories(composed_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(composed_tests PRIVATE HEXAXON_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_link_libraries(composed_tests PRIVATE app doctest::doctest_with_main hexaxon_warnings)
add_test(NAME composed COMMAND composed_tests)

# Run by hand after changing composed.cpp: writes examples/sorting.hxn and turing.hxn.
add_executable(compose_examples app/compose_examples.cpp app/composed.cpp)
target_include_directories(compose_examples PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(compose_examples PRIVATE HEXAXON_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_link_libraries(compose_examples PRIVATE app hexaxon_warnings)

add_executable(ui_tests
  ui/geometry_test.cpp
  ui/gestures_test.cpp)
target_compile_definitions(ui_tests PRIVATE HEXAXON_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_link_libraries(ui_tests PRIVATE ui doctest::doctest_with_main hexaxon_warnings)
add_test(NAME ui COMMAND ui_tests)

# Speed only makes sense without sanitizers and with optimizations.
if(CMAKE_BUILD_TYPE STREQUAL "Release")
  add_executable(engine_benchmark core/engine_benchmark.cpp)
  target_link_libraries(engine_benchmark PRIVATE core hexaxon_warnings)
  add_test(NAME engine_speed COMMAND engine_benchmark)
endif()
