#include "app/window_title.h"

namespace hexaxon {

std::string windowTitle(const std::string& fileName, bool modified) {
    if (fileName.empty() && !modified) return "Hexaxon";
    return (fileName.empty() ? "senza nome" : fileName) + (modified ? " •" : "") + " — Hexaxon";
}

}  // namespace hexaxon
