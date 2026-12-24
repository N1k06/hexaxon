// Compiled only in sanitized builds. Silences leaks at exit inside system
// libraries; leaks in our code, ImGui and GLFW are still reported.
extern "C" const char* __lsan_default_suppressions();

extern "C" const char* __lsan_default_suppressions() {
    return "leak:libfontconfig.so\n"      // loaded by libdecor's GTK plugin
           "leak:libwayland-client.so\n"  // same
           "leak:<unknown module>\n";     // Mesa driver, unloaded before the check
}
