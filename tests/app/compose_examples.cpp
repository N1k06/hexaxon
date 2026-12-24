// Saves the composed circuits in examples/.
#include <cstdio>
#include <exception>
#include <filesystem>
#include <utility>

#include "app/composed.h"
#include "core/hxn.h"

int main() try {
    using namespace hexaxon;
    const std::filesystem::path folder = std::filesystem::path(HEXAXON_SOURCE_DIR) / "examples";
    for (const auto& [name, circuit] : {std::pair{"sorting.hxn", test::sortingNetwork()},
                                        std::pair{"turing.hxn", test::turingMachine()}}) {
        if (const auto error = writeHxn(folder / name, circuit)) {
            std::fprintf(stderr, "%s\n", error->c_str());
            return 1;
        }
        std::printf("%s: %zu neurons, %zu synapses\n", name, circuit.neurons.size(), circuit.synapses.size());
    }
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
