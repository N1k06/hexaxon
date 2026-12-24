#pragma once

#include <string>

namespace hexaxon {

// An empty file name means that the circuit has never been saved.
std::string windowTitle(const std::string& fileName, bool modified);

}  // namespace hexaxon
