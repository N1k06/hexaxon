# Pinned third-party libraries. Adding one requires a decision in docs/ARCHITECTURE.md.
include(FetchContent)

set(GLFW_BUILD_DOCS OFF CACHE INTERNAL "")
set(GLFW_BUILD_TESTS OFF CACHE INTERNAL "")
set(GLFW_BUILD_EXAMPLES OFF CACHE INTERNAL "")
set(GLFW_INSTALL OFF CACHE INTERNAL "")
set(NFD_PORTAL ON CACHE INTERNAL "")
set(NFD_BUILD_TESTS OFF CACHE INTERNAL "")
set(NFD_INSTALL OFF CACHE INTERNAL "")
set(DOCTEST_WITH_TESTS OFF CACHE INTERNAL "")
set(DOCTEST_NO_INSTALL ON CACHE INTERNAL "")

FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG v1.93.1 GIT_SHALLOW TRUE SYSTEM)
FetchContent_Declare(nlohmann_json
  GIT_REPOSITORY https://github.com/nlohmann/json.git
  GIT_TAG v3.12.0 GIT_SHALLOW TRUE SYSTEM)
FetchContent_Declare(doctest
  GIT_REPOSITORY https://github.com/doctest/doctest.git
  GIT_TAG v2.5.3 GIT_SHALLOW TRUE SYSTEM)
FetchContent_MakeAvailable(imgui nlohmann_json doctest)

if(NOT EMSCRIPTEN)
  FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4 GIT_SHALLOW TRUE SYSTEM)
  FetchContent_Declare(nfd
    GIT_REPOSITORY https://github.com/btzy/nativefiledialog-extended.git
    GIT_TAG v1.4.1 GIT_SHALLOW TRUE SYSTEM)
  FetchContent_MakeAvailable(glfw nfd)
  find_package(OpenGL REQUIRED)
endif()

# ImGui ships no CMake build. The core and the platform backends are separate
# targets, so that ui sees ImGui but not GLFW or OpenGL.
add_library(imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp)
target_include_directories(imgui SYSTEM PUBLIC
  ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/misc/cpp)
# A large circuit needs more than 65536 vertices in one draw list.
target_compile_definitions(imgui PUBLIC "ImDrawIdx=unsigned int")

add_library(imgui_glfw_opengl3 STATIC
  ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui_glfw_opengl3 SYSTEM PUBLIC ${imgui_SOURCE_DIR}/backends)
if(EMSCRIPTEN)
  # GLFW for the browser; the version comes with Emscripten.
  target_compile_options(imgui_glfw_opengl3 PUBLIC --use-port=contrib.glfw3)
  target_compile_definitions(imgui_glfw_opengl3 PRIVATE IMGUI_IMPL_OPENGL_ES3)
  target_link_options(imgui_glfw_opengl3 PUBLIC --use-port=contrib.glfw3)
  target_link_libraries(imgui_glfw_opengl3 PUBLIC imgui)
else()
  target_link_libraries(imgui_glfw_opengl3 PUBLIC imgui glfw OpenGL::GL)
endif()

# embed_font(target file symbol): compiles a font into the target, as <symbol>.inc
# with <symbol>_compressed_data and <symbol>_compressed_size.
add_executable(font_to_c ${imgui_SOURCE_DIR}/misc/fonts/binary_to_compressed_c.cpp)
if(EMSCRIPTEN)
  target_link_options(font_to_c PRIVATE -sNODERAWFS=1)  # it runs in Node while building
endif()
function(embed_font target file symbol)
  set(folder ${CMAKE_CURRENT_BINARY_DIR}/fonts)
  file(MAKE_DIRECTORY ${folder})
  add_custom_command(
    OUTPUT ${folder}/${symbol}.inc
    COMMAND font_to_c -u8 ${CMAKE_CURRENT_SOURCE_DIR}/${file} ${symbol} > ${folder}/${symbol}.inc
    DEPENDS font_to_c ${file}
    VERBATIM)
  target_sources(${target} PRIVATE ${folder}/${symbol}.inc)
  target_include_directories(${target} SYSTEM PRIVATE ${folder})
endfunction()
