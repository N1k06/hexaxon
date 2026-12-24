// The files the user opens or saves pass through the memory of the page:
// kFiles holds copies, kExamples the circuits that come with it.

#include <algorithm>
#include <filesystem>
#include <string>
#include <utility>

#include <GLFW/emscripten_glfw3.h>
#include <GLFW/glfw3.h>
#include <emscripten.h>
#include <emscripten/html5.h>
#include <imgui.h>

#include "platform.h"

namespace {

const std::filesystem::path kFiles = "/files";
const std::filesystem::path kExamples = "/examples";

hexaxon::ActionQueue pending;
bool unsaved = false;

}  // namespace

// Called from JavaScript.
extern "C" {
EMSCRIPTEN_KEEPALIVE void hexaxonFileChosen(const char* path, bool insert) {
    if (insert) {
        pending.push_back(hexaxon::InsertFile{path});
    } else {
        pending.push_back(hexaxon::OpenFile{path});
    }
}
EMSCRIPTEN_KEEPALIVE void hexaxonPasted(const char* text) {
    pending.push_back(hexaxon::Paste{text});
}
EMSCRIPTEN_KEEPALIVE void hexaxonFailed(const char* message) {
    pending.push_back(hexaxon::RejectInput{message});
}
}

// clang-format off
EM_JS(void, chooseFile, (const char* folder, bool insert), {
    const target = UTF8ToString(folder);
    const input = document.createElement('input');
    input.type = 'file';
    input.accept = '.hxn';
    input.onchange = async () => {
        const file = input.files[0];
        if (!file) return;
        try {
            const path = target + '/' + file.name;
            FS.writeFile(path, new Uint8Array(await file.arrayBuffer()));
            Module.ccall('hexaxonFileChosen', null, ['string', 'boolean'], [path, insert]);
        } catch (error) {
            Module.ccall('hexaxonFailed', null, ['string'], ['impossibile leggere ' + file.name]);
        }
    };
    input.click();
});

// Returns a new string, or null if cancelled.
EM_JS(char*, askForName, (const char* proposed), {
    const name = window.prompt('Nome del file da scaricare', UTF8ToString(proposed));
    return name === null ? 0 : stringToNewUTF8(name);
});

EM_JS(void, download, (const char* path, const char* name), {
    const link = document.createElement('a');
    link.href = URL.createObjectURL(new Blob([FS.readFile(UTF8ToString(path))], {type: 'application/json'}));
    link.download = UTF8ToString(name);
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 60000);
});

EM_JS(void, readClipboard, (), {
    const failed = () => Module.ccall('hexaxonFailed', null, ['string'],
                                      ['il browser non permette di leggere gli appunti: usa Ctrl+V']);
    if (!navigator.clipboard || !navigator.clipboard.readText) return failed();
    navigator.clipboard.readText().then(
        text => Module.ccall('hexaxonPasted', null, ['string'], [text]), failed);
});

EM_JS(void, writeClipboard, (const char* text), {
    const failed = () => Module.ccall('hexaxonFailed', null, ['string'],
                                      ['il browser non permette di scrivere negli appunti']);
    if (!navigator.clipboard) return failed();
    navigator.clipboard.writeText(UTF8ToString(text)).catch(failed);
});

// GLFW would replace the clipboard with a space when nothing is selected.
EM_JS(void, keepClipboardOnEmptyCopy, (), {
    for (const event of ['copy', 'cut']) {
        window.addEventListener(event, e => e.stopImmediatePropagation(), true);
    }
});
// clang-format on

namespace hexaxon::platform {

namespace {

// Whether a key is for the browser: reload, zoom, tabs, developer tools...
bool belongsToBrowser(GLFWwindow*, int key, int, int, int mods) {
    if (key >= GLFW_KEY_F1 && key <= GLFW_KEY_F25) return true;
    if (!(mods & GLFW_MOD_CONTROL)) return false;
    if (key >= GLFW_KEY_ESCAPE) return false;  // moving and deleting in a text field
    constexpr int kOurs[] = {GLFW_KEY_A, GLFW_KEY_D, GLFW_KEY_F, GLFW_KEY_O, GLFW_KEY_S, GLFW_KEY_Z};
    return std::ranges::find(kOurs, key) == std::end(kOurs);  // C, V and X pass through too
}

const char* onLeavingPage(int, const void*, void*) {
    return unsaved ? "Ci sono modifiche non salvate" : nullptr;
}

}  // namespace

const char* prepareWindow() {
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    glfwWindowHint(GLFW_SCALE_FRAMEBUFFER, GLFW_TRUE);
    emscripten_glfw_set_next_window_canvas_selector("#canvas");
    return "#version 300 es";
}

void start(GLFWwindow* window, UiState& ui) {
    emscripten_glfw_make_canvas_resizable(window, "window", nullptr);
    emscripten::glfw3::SetBrowserKeyCallback(belongsToBrowser);
    emscripten_set_beforeunload_callback(nullptr, onLeavingPage);
    keepClipboardOnEmptyCopy();
    ImGui::GetPlatformIO().Platform_SetClipboardTextFn = [](ImGuiContext*, const char* text) {
        writeClipboard(text);
    };

    std::filesystem::create_directory(kFiles);
    ui.browser = true;
    for (const auto& entry : std::filesystem::directory_iterator(kExamples)) {
        ui.examples.push_back(entry.path());
    }
    std::ranges::sort(ui.examples);
}

void showFileDialog(AppState& state) {
    const FileDialog dialog = *state.dialog;
    update(state, CloseDialog{});  // nobody tells when the user gives up
    if (dialog != FileDialog::Save) {
        chooseFile(kFiles.c_str(), dialog == FileDialog::Insert);
        return;
    }
    char* chosen = askForName(state.path.empty() ? "circuito.hxn" : state.path.filename().c_str());
    if (!chosen) return;
    std::string name = chosen;
    std::free(chosen);
    std::ranges::replace(name, '/', '-');
    if (name.empty()) return;
    if (!name.ends_with(".hxn")) name += ".hxn";
    pending.push_back(SaveFile{kFiles / name});
}

void requestPaste() {
    readClipboard();
}

ActionQueue answers() {
    return std::exchange(pending, {});
}

void perform(AppState& state, const Action& action) {
    std::filesystem::path target;
    if (const auto* save = std::get_if<SaveFile>(&action)) {
        target = save->path;
    } else if (std::holds_alternative<Save>(action) && !state.path.empty()) {
        target = kFiles / state.path.filename();  // the examples stay as they are
    }
    if (target.empty()) {
        update(state, action);
        return;
    }
    update(state, SaveFile{target});
    if (state.message.empty()) download(target.c_str(), target.filename().c_str());
}

void present(GLFWwindow*) {}  // the browser does it between frames

void setTitle(GLFWwindow*, const std::string& title, bool modified) {
    unsaved = modified;
    static std::string current;
    if (title == current) return;
    current = title;
    emscripten_set_window_title(title.c_str());
}

void run(bool (*frame)()) {
    static bool (*body)();
    body = frame;
    emscripten_set_main_loop([] { body(); }, 0, true);
}

}  // namespace hexaxon::platform
