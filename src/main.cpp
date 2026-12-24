#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <nfd.h>

#include "app/state.h"
#include "app/window_title.h"
#include "ui/ui.h"

namespace {

// Shows the dialog the state asks for and answers with an action. It blocks.
hexaxon::Action showFileDialog(const hexaxon::AppState& state) {
    const nfdu8filteritem_t filter{"Circuiti Hexaxon", "hxn"};
    const std::string folder = state.path.empty() ? "" : state.path.parent_path().string();
    const char* start = folder.empty() ? nullptr : folder.c_str();
    const bool open = state.dialog != hexaxon::FileDialog::Save;

    if (NFD_Init() != NFD_OKAY) {
        return hexaxon::CloseDialog{"finestra dei file non disponibile: serve xdg-desktop-portal"};
    }
    nfdu8char_t* chosen = nullptr;
    const std::string name = state.path.empty() ? "circuito.hxn" : state.path.filename().string();
    const nfdresult_t result = open ? NFD_OpenDialogU8(&chosen, &filter, 1, start)
                                    : NFD_SaveDialogU8(&chosen, &filter, 1, start, name.c_str());
    hexaxon::Action answer = hexaxon::CloseDialog{};
    if (result == NFD_OKAY) {
        const std::filesystem::path path = chosen;
        NFD_FreePathU8(chosen);
        if (state.dialog == hexaxon::FileDialog::Insert) {
            answer = hexaxon::InsertFile{path};
        } else if (open) {
            answer = hexaxon::OpenFile{path};
        } else {
            answer = hexaxon::SaveFile{path};
        }
    } else if (result == NFD_ERROR) {
        const char* error = NFD_GetError();
        const std::string reason = error ? error : "errore sconosciuto";
        // This is how the portal reports a dialog closed by the window manager:
        // for the user it is the same as cancelling.
        if (reason.find("ended abruptly") == std::string::npos) {
            answer = hexaxon::CloseDialog{"finestra dei file non disponibile: " + reason};
        }
    }
    NFD_Quit();
    return answer;
}

void onGlfwError(int code, const char* description) {
    std::fprintf(stderr, "GLFW error %d: %s\n", code, description);
}

// One iteration of the main loop. It never waits, so a web build stays possible.
void frame(GLFWwindow* window, hexaxon::AppState& state, hexaxon::UiState& ui) {
    glfwPollEvents();
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    hexaxon::ActionQueue actions;
    hexaxon::drawUi(state, ui, actions);
    for (const hexaxon::Action& action : actions) {
        hexaxon::update(state, action);
    }
    hexaxon::tick(state, ImGui::GetIO().DeltaTime);

    ImGui::Render();
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

}  // namespace

int main(int argc, char** argv) {
    glfwSetErrorCallback(onGlfwError);
    if (!glfwInit()) {
        return EXIT_FAILURE;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
    glfwWindowHintString(GLFW_WAYLAND_APP_ID, "hexaxon");

    std::string title = hexaxon::windowTitle("", false);
    GLFWwindow* window = glfwCreateWindow(1280, 800, title.c_str(), nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return EXIT_FAILURE;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;  // fixed layout, nothing to remember
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 130");

    hexaxon::UiState ui;
    hexaxon::setUpUi(ui);
    hexaxon::AppState state;
    if (argc > 1) {
        hexaxon::update(state, hexaxon::OpenFile{argv[1]});
    }

    while (!state.quit) {
        frame(window, state, ui);
        glfwSwapBuffers(window);
        if (state.dialog) {
            hexaxon::update(state, showFileDialog(state));
        }
        if (glfwWindowShouldClose(window)) {
            glfwSetWindowShouldClose(window, GLFW_FALSE);
            hexaxon::update(state, hexaxon::Leave{hexaxon::Leaving::Quit});
        }
        const std::string wanted =
            hexaxon::windowTitle(state.path.filename().string(), state.modified);
        if (wanted != title) {
            title = wanted;
            glfwSetWindowTitle(window, title.c_str());
        }
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_SUCCESS;
}
