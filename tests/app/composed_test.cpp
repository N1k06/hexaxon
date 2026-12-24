#include "app/composed.h"

#include <algorithm>
#include <array>
#include <filesystem>

#include <doctest/doctest.h>

#include "core/hxn.h"
#include "core/simulator.h"

using namespace hexaxon;

namespace {

const std::filesystem::path kExamples = std::filesystem::path(HEXAXON_SOURCE_DIR) / "examples";

Neuron& labelled(Circuit& circuit, const std::string& label) {
    const auto it = std::ranges::find(circuit.neurons, label, &Neuron::label);
    REQUIRE_MESSAGE(it != circuit.neurons.end(), label);
    return *it;
}

std::vector<std::int32_t> train(int length, int start = 0) {
    std::vector<std::int32_t> times;
    for (int t = 0; t < length; ++t) times.push_back(start + t);
    return times;
}

}  // namespace

TEST_CASE("the files in examples/ are what the editor produces") {
    for (const auto& [name, circuit] : {std::pair{"sorting.hxn", test::sortingNetwork()},
                                        std::pair{"turing.hxn", test::turingMachine()}}) {
        CAPTURE(name);
        const ReadResult file = readHxn(kExamples / name);
        REQUIRE_MESSAGE(file.circuit, file.error);
        CHECK(*file.circuit == circuit);
    }
}

TEST_CASE("the sorting network sorts every combination of trains") {
    const Circuit circuit = *readHxn(kExamples / "sorting.hxn").circuit;
    Network network = compile(circuit);
    std::array<std::int32_t, 4> in{};
    std::array<std::int32_t, 4> out{};
    Circuit copy = circuit;
    for (std::size_t k = 0; k < 4; ++k) {
        in[k] = static_cast<std::int32_t>(&labelled(copy, "in" + std::to_string(k + 1)) - copy.neurons.data());
        out[k] = static_cast<std::int32_t>(&labelled(copy, "out" + std::to_string(k + 1)) - copy.neurons.data());
    }
    constexpr std::int32_t kFirst = 42;  // first step of the results
    int wrong = 0;
    for (int code = 0; code < 11 * 11 * 11 * 11; ++code) {
        std::array<int, 4> lengths = {code % 11, code / 11 % 11, code / 121 % 11, code / 1331};
        network.stimulus.clear();
        for (std::int32_t t = 0; t < 10; ++t) {
            for (std::size_t k = 0; k < 4; ++k) {
                if (t < lengths[k]) network.stimulus.push_back({t, in[k]});
            }
        }
        std::ranges::sort(network.stimulus);
        std::ranges::sort(lengths);
        Simulator simulator(network);
        std::array<std::vector<std::int32_t>, 4> got;
        for (std::int32_t t = 0; t < 70; ++t) {
            simulator.step();
            for (std::size_t k = 0; k < 4; ++k) {
                if (std::ranges::binary_search(simulator.spikes(), out[k])) got[k].push_back(t);
            }
        }
        for (std::size_t k = 0; k < 4; ++k) wrong += got[k] != train(lengths[k], kFirst);
    }
    CHECK(wrong == 0);
}

TEST_CASE("the Turing machine inverts every tape and halts") {
    const Circuit original = *readHxn(kExamples / "turing.hxn").circuit;
    constexpr int kSteps = 600;
    for (int length = 0; length <= 8; ++length) {
        for (int bits = 0; bits < 1 << length; ++bits) {
            CAPTURE(length);
            CAPTURE(bits);
            Circuit circuit = original;
            // Spikes of a cell in one turn: 0 if blank, 1 for 0, 2 for 1.
            std::vector<int> expected(8, 0);
            for (int i = 0; i < 8; ++i) {
                const int bit = bits >> i & 1;
                labelled(circuit, "write" + std::to_string(i + 1)).stimulus = train(i < length ? bit + 1 : 0);
                if (i < length) expected[static_cast<std::size_t>(i)] = 2 - bit;
            }
            const auto index = [&](const std::string& label) {
                return static_cast<std::size_t>(&labelled(circuit, label) - circuit.neurons.data());
            };
            const std::size_t halt = index("halt");
            const std::array<std::size_t, 3> working = {index("symbol"), index("pen"), index("move")};

            Simulator simulator(compile(circuit));
            std::vector<int> spikesAtTheEnd(circuit.neurons.size(), 0);
            int halted = -1;
            int halts = 0;
            int lastWork = -1;
            for (int t = 0; t < kSteps; ++t) {
                simulator.step();
                for (const std::int32_t spike : simulator.spikes()) {
                    const auto i = static_cast<std::size_t>(spike);
                    if (i == halt) halted = t, ++halts;
                    if (std::ranges::find(working, i) != working.end()) lastWork = t;
                    if (t >= kSteps - 10) ++spikesAtTheEnd[i];
                }
            }
            REQUIRE(halts == 1);
            REQUIRE(lastWork < halted);
            for (int i = 0; i < 8; ++i) {
                const std::string number = std::to_string(i + 1);
                REQUIRE(spikesAtTheEnd[index("cell" + number)] == expected[static_cast<std::size_t>(i)]);
                // The head stays on the first blank cell.
                REQUIRE(spikesAtTheEnd[index("head" + number)] == (i == length ? 10 : 0));
            }
        }
    }
}
