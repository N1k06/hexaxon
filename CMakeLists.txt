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

if(EMSCRIPTEN)
  # Reading a wrong file relies on exceptions, which Emscripten leaves out.
  add_compile_options(-fwasm-exceptions)
  add_link_options(-fwasm-exceptions -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=1MB)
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

add_executable(hexaxon src/main.cpp)
target_link_libraries(hexaxon PRIVATE ui app imgui_glfw_opengl3 hexaxon_warnings)
if(EMSCRIPTEN)
  # A static page in build/web/site, with the examples inside.
  target_sources(hexaxon PRIVATE src/browser.cpp)
  file(GLOB examples CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/examples/*.hxn)
  set_target_properties(hexaxon PROPERTIES
    OUTPUT_NAME index SUFFIX .html RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/site
    LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/web/index.html;${examples}")
  target_link_options(hexaxon PRIVATE
    -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sENVIRONMENT=web
    -sEXPORTED_RUNTIME_METHODS=ccall -sFORCE_FILESYSTEM=1
    "SHELL:--shell-file ${CMAKE_CURRENT_SOURCE_DIR}/src/web/index.html"
    "SHELL:--embed-file ${CMAKE_CURRENT_SOURCE_DIR}/examples@/examples")
else()
  target_sources(hexaxon PRIVATE src/desktop.cpp)
  target_link_libraries(hexaxon PRIVATE nfd)
endif()
if(HEXAXON_SANITIZE)
  target_sources(hexaxon PRIVATE src/lsan_suppressions.cpp)
endif()

enable_testing()
add_subdirectory(tests)
