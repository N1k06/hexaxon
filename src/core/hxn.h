#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include "core/circuit.h"

namespace hexaxon {

struct ReadResult {
    std::optional<Circuit> circuit;
    std::string error;  // in Italian, set when there is no circuit
};

ReadResult parseHxn(std::string_view text);
ReadResult readHxn(const std::filesystem::path& path);

// Canonical form: every field explicit, one element per line, as in examples/.
std::string formatHxn(const Circuit& circuit);

// Returns an error message, or nothing on success. The circuit must be valid.
std::optional<std::string> writeHxn(const std::filesystem::path& path, const Circuit& circuit);

}  // namespace hexaxon
