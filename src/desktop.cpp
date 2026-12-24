#include <filesystem>
#include <string>
#include <utility>

#include <GLFW/glfw3.h>
#include <nfd.h>

#include "platform.h"

namespace hexaxon::platform {

namespace {

ActionQueue pending;

Action askForFile(const AppState& state) {
    const nfdu8filteritem_t filter{"Circuiti Hexaxon", "hxn"};
    const std::string folder = state.path.empty() ? "" : state.path.parent_path().string();
    const char* start = folder.empty() ? nullptr : folder.c_str();
    const bool open = state.dialog != FileDialog::Save;

    if (NFD_Init() != NFD_OKAY) {
        return CloseDialog{"finestra dei file non disponibile: serve xdg-desktop-portal"};
    }
    nfdu8char_t* chosen = nullptr;
    const std::string name = state.path.empty() ? "circuito.hxn" : state.path.filename().string();
    const nfdresult_t result = open ? NFD_OpenDialogU8(&chosen, &filter, 1, start)
                                    : NFD_SaveDialogU8(&chosen, &filter, 1, start, name.c_str());
    Action answer = CloseDialog{};
    if (result == NFD_OKAY) {
        const std::filesystem::path path = chosen;
        NFD_FreePathU8(chosen);
        if (state.dialog == FileDialog::Insert) {
            answer = InsertFile{path};
        } else if (open) {
            answer = OpenFile{path};
        } else {
            answer = SaveFile{path};
        }
    } else if (result == NFD_ERROR) {
        const char* error = NFD_GetError();
        const std::string reason = error ? error : "errore sconosciuto";
        // This is how the portal reports a dialog closed by the window manager:
        // for the user it is the same as cancelling.
        if (reason.find("ended abruptly") == std::string::npos) {
            answer = CloseDialog{"finestra dei file non disponibile: " + reason};
        }
    }
    NFD_Quit();
    return answer;
}

}  // namespace

const char* prepareWindow() {
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
    glfwWindowHintString(GLFW_WAYLAND_APP_ID, "hexaxon");
    return "#version 130";
}

void start(GLFWwindow*, UiState&) {
    glfwSwapInterval(1);
}

// It blocks until the user has chosen.
void showFileDialog(AppState& state) {
    pending.push_back(askForFile(state));
}

void requestPaste() {}  // the menu reads the clipboard directly

ActionQueue answers() {
    return std::exchange(pending, {});
}

void perform(AppState& state, const Action& action) {
    update(state, action);
}

void present(GLFWwindow* window) {
    glfwSwapBuffers(window);
}

void setTitle(GLFWwindow* window, const std::string& title, bool) {
    static std::string current;
    if (title == current) return;
    current = title;
    glfwSetWindowTitle(window, title.c_str());
}

void run(bool (*frame)()) {
    while (frame()) {
    }
}

}  // namespace hexaxon::platform
