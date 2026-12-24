cmake_minimum_required(VERSION 3.24)
project(hexaxon LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(HEXAXON_SANITIZE "Build with ASan and UBSan" OFF)
if(HEXAXON_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

include(cmake/dependencies.cmake)

add_library(hexaxon_warnings INTERFACE)
# Fields left out of a designated initializer take their default on purpose.
target_compile_options(hexaxon_warnings INTERFACE
  -Wall -Wextra -Wpedantic -Wno-missing-field-initializers)

# Dependencies only point downwards: core <- app <- ui <- main.
# core and app must never link ImGui, GLFW or OpenGL.
add_library(core STATIC
  src/core/hex.cpp
  src/core/circuit.cpp
  src/core/hxn.cpp
  src/core/network.cpp
  src/core/simulator.cpp)
target_include_directories(core PUBLIC src)
target_link_libraries(core PRIVATE hexaxon_warnings nlohmann_json::nlohmann_json)

add_library(app STATIC
  src/app/camera.cpp
  src/app/edit.cpp
  src/app/history.cpp
  src/app/session.cpp
  src/app/state.cpp
  src/app/window_title.cpp)
target_include_directories(app PUBLIC src)
target_link_libraries(app PUBLIC core PRIVATE hexaxon_warnings)

add_library(ui STATIC
  src/ui/canvas.cpp
  src/ui/circuit_view.cpp
  src/ui/geometry.cpp
  src/ui/gestures.cpp
  src/ui/inspector.cpp
  src/ui/raster.cpp
  src/ui/toolbar.cpp
  src/ui/ui.cpp)
embed_font(ui assets/fonts/DejaVuSans.ttf dejavu_sans)
embed_font(ui assets/fonts/DejaVuSans-Bold.ttf dejavu_sans_bold)
target_include_directories(ui PUBLIC src)
target_link_libraries(ui PUBLIC app core imgui PRIVATE hexaxon_warnings)

add_executable(hexaxon src/main.cpp src/desktop.cpp)
target_link_libraries(hexaxon PRIVATE ui app imgui_glfw_opengl3 nfd hexaxon_warnings)
if(HEXAXON_SANITIZE)
  target_sources(hexaxon PRIVATE src/lsan_suppressions.cpp)
endif()

enable_testing()
add_subdirectory(tests)
