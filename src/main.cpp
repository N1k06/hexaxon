#include <cstdio>
#include <cstdlib>
#include <string>

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include "app/state.h"
#include "app/window_title.h"
#include "platform.h"
#include "ui/ui.h"

namespace {

namespace platform = hexaxon::platform;

struct Program {
    GLFWwindow* window = nullptr;
    hexaxon::AppState state;
    hexaxon::UiState ui;
};
Program* program = nullptr;

void onGlfwError(int code, const char* description) {
    std::fprintf(stderr, "GLFW error %d: %s\n", code, description);
}

// One iteration of the main loop; it never waits. Returns whether to go on.
bool frame() {
    auto& [window, state, ui] = *program;
    glfwPollEvents();
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    hexaxon::ActionQueue actions = platform::answers();
    hexaxon::drawUi(state, ui, actions);
    for (const hexaxon::Action& action : actions) {
        platform::perform(state, action);
    }
    hexaxon::tick(state, ImGui::GetIO().DeltaTime);

    ImGui::Render();
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    platform::present(window);

    if (state.dialog) platform::showFileDialog(state);
    if (ui.pasteRequested) platform::requestPaste();
    ui.pasteRequested = false;
    if (glfwWindowShouldClose(window)) {
        glfwSetWindowShouldClose(window, GLFW_FALSE);
        platform::perform(state, hexaxon::Leave{hexaxon::Leaving::Quit});
    }
    platform::setTitle(window, hexaxon::windowTitle(state.path.filename().string(), state.modified),
                       state.modified);
    return !state.quit;
}

}  // namespace

int main(int argc, char** argv) {
    glfwSetErrorCallback(onGlfwError);
    if (!glfwInit()) {
        return EXIT_FAILURE;
    }
    const char* glsl = platform::prepareWindow();
    GLFWwindow* window =
        glfwCreateWindow(1280, 800, hexaxon::windowTitle("", false).c_str(), nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return EXIT_FAILURE;
    }
    glfwMakeContextCurrent(window);

    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;  // fixed layout, nothing to remember
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl);

    program = new Program;
    program->window = window;
    hexaxon::setUpUi(program->ui);
    platform::start(window, program->ui);
    if (argc > 1) {
        hexaxon::update(program->state, hexaxon::OpenFile{argv[1]});
    }
    platform::run(frame);

    delete program;
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_SUCCESS;
}
