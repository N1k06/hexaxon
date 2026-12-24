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
target_compile_options(hexaxon_warnings INTERFACE -Wall -Wextra -Wpedantic)

# Dependencies only point downwards: core <- app <- ui <- main.
# core and app must never link ImGui, GLFW or OpenGL.
add_library(core STATIC src/core/hex.cpp)
target_include_directories(core PUBLIC src)
target_link_libraries(core PRIVATE hexaxon_warnings nlohmann_json::nlohmann_json)

add_library(app STATIC src/app/window_title.cpp)
target_include_directories(app PUBLIC src)
target_link_libraries(app PUBLIC core PRIVATE hexaxon_warnings)
