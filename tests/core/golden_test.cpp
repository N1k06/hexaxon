#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include "core/hxn.h"
#include "core/simulator.h"
#include "files.h"

using namespace hexaxon;

TEST_CASE("the engine reproduces the golden traces at every step") {
    const auto paths = test::filesIn("tests/golden", ".json");
    REQUIRE(paths.size() >= 15);
    for (const auto& path : paths) {
        CAPTURE(path.string());
        const auto golden = nlohmann::json::parse(test::readText(path));
        const ReadResult file = readHxn(test::kRoot / golden.at("circuit").get<std::string>());
        REQUIRE_MESSAGE(file.circuit, file.error);

        Simulator simulator(compile(*file.circuit));
        REQUIRE(golden.at("trace").size() == 64);
        for (const auto& expected : golden.at("trace")) {
            CAPTURE(simulator.time());
            REQUIRE(expected.at("t") == simulator.time());
            simulator.step();
            std::vector<std::int32_t> ids;
            for (const std::int32_t i : simulator.spikes()) {
                ids.push_back(file.circuit->neurons[static_cast<std::size_t>(i)].id);
            }
            REQUIRE(ids == expected.at("spikes").get<std::vector<std::int32_t>>());
            REQUIRE(simulator.potential() ==
                    expected.at("potential").get<std::vector<std::int32_t>>());
            REQUIRE(simulator.refractory() ==
                    expected.at("refractory").get<std::vector<std::int32_t>>());
        }
    }
}
