#pragma once

// What main needs from the system. desktop.cpp and browser.cpp implement it;
// each build has one of the two.

#include "app/state.h"
#include "ui/ui.h"

struct GLFWwindow;

namespace hexaxon::platform {

// Hints for the window about to be created. Returns the GLSL version to use.
const char* prepareWindow();
// After ImGui has been set up.
void start(GLFWwindow* window, UiState& ui);

// Answers state.dialog, which is set: at once or in a later call of answers().
void showFileDialog(AppState& state);
// The clipboard, for whom chose Paste from the menu of a browser.
void requestPaste();
// What has arrived since the last call.
ActionQueue answers();

// update(), plus what saving means here.
void perform(AppState& state, const Action& action);
// Called at every frame.
void present(GLFWwindow* window);
void setTitle(GLFWwindow* window, const std::string& title, bool modified);

// Calls frame() until it returns false. In a browser it never returns.
void run(bool (*frame)());

}  // namespace hexaxon::platform
