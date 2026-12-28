// Properties P2-P8 of docs/MODEL.md on random networks. P1 (the trajectory is
// unique) holds by construction and is covered by the golden traces.
#include <algorithm>
#include <random>

#include <doctest/doctest.h>

#include "core/simulator.h"

using namespace hexaxon;

namespace {

constexpr int kSteps = 80;
constexpr int kCircuits = 300;

using Raster = std::vector<std::vector<std::int32_t>>;

class Random {
public:
    explicit Random(unsigned seed) : engine_(seed) {}
    int between(int min, int max) {  // inclusive; small ranges, the bias does not matter
        return min + static_cast<int>(engine_() % static_cast<unsigned>(max - min + 1));
    }
    bool chance(int percent) { return between(1, 100) <= percent; }
    std::mt19937& engine() { return engine_; }

private:
    std::mt19937 engine_;
};

// Every other circuit has more synapses between the same neurons.
Circuit randomCircuit(Random& random, bool parallel) {
    constexpr int kWeights[] = {-3, -2, -1, 1, 1, 2, 3};
    constexpr int kDelays[] = {1, 1, 2, 3, 7};
    Circuit c;
    const int count = random.between(2, 10);
    for (int i = 1; i <= count; ++i) {
        Neuron n{.id = i, .position = {i, 0}};
        n.threshold = random.between(1, 6);
        n.refractory = random.between(0, 4);
        n.leak = random.chance(66) ? 0 : random.between(0, n.threshold - 1);
        for (int t = 0; t < 50; ++t) {
            if (random.chance(12)) n.stimulus.push_back(t);
        }
        c.neurons.push_back(n);
    }
    for (int a = 1; a <= count; ++a) {
        for (int b = 1; b <= count; ++b) {
            if (parallel) {
                for (const int delay : {1, 2, 3, 7}) {
                    if (random.chance(12)) c.synapses.push_back({a, b, kWeights[random.between(0, 6)], delay});
                }
            } else if (random.chance(30)) {
                c.synapses.push_back({a, b, kWeights[random.between(0, 6)], kDelays[random.between(0, 4)]});
            }
        }
    }
    return c;
}

Raster run(Simulator simulator, int steps = kSteps) {
    Raster raster;
    for (int t = 0; t < steps; ++t) {
        simulator.step();
        raster.push_back(simulator.spikes());
    }
    return raster;
}

Raster run(const Circuit& circuit, int steps = kSteps) {
    REQUIRE_FALSE(findError(circuit));
    return run(Simulator(compile(circuit)), steps);
}

template <typename Check>
void forRandomCircuits(Check check) {
    Random random(1);
    std::size_t spikes = 0;
    for (int k = 0; k < kCircuits; ++k) {
        CAPTURE(k);
        const Circuit circuit = randomCircuit(random, k % 2 == 1);
        const Raster raster = run(circuit);
        for (const auto& row : raster) spikes += row.size();
        check(circuit, raster, random);
    }
    CHECK(spikes > 10'000);  // the networks are not silent
}

}  // namespace

TEST_CASE("P2: the state is bounded and spikes are at least R + 1 steps apart") {
    forRandomCircuits([](const Circuit& c, const Raster&, Random&) {
        Simulator simulator(compile(c));
        std::vector<std::int64_t> last(c.neurons.size(), -10'000);
        for (std::int64_t t = 0; t < kSteps; ++t) {
            simulator.step();
            for (std::size_t i = 0; i < c.neurons.size(); ++i) {
                const auto v = simulator.potential()[i];
                const auto rho = simulator.refractory()[i];
                REQUIRE((v >= 0 && v < c.neurons[i].threshold));
                REQUIRE((rho >= 0 && rho <= c.neurons[i].refractory));
                REQUIRE((v == 0 || rho == 0));
            }
            for (const auto spike : simulator.spikes()) {
                const auto i = static_cast<std::size_t>(spike);
                REQUIRE(t - last[i] > c.neurons[i].refractory);
                last[i] = t;
            }
        }
    });
}

TEST_CASE("P3: delaying every stimulus delays the raster") {
    forRandomCircuits([](Circuit c, const Raster& raster, Random&) {
        constexpr int kShift = 9;
        for (Neuron& n : c.neurons) {
            for (auto& t : n.stimulus) t += kShift;
        }
        Raster expected(kShift);
        expected.insert(expected.end(), raster.begin(), raster.end());
        REQUIRE(run(c, kSteps + kShift) == expected);
    });
}

TEST_CASE("P4: the order of neurons and synapses does not matter") {
    forRandomCircuits([](Circuit c, const Raster& raster, Random& random) {
        std::shuffle(c.neurons.begin(), c.neurons.end(), random.engine());
        std::shuffle(c.synapses.begin(), c.synapses.end(), random.engine());
        Raster shuffled = run(c);
        Circuit reordered = c;
        std::shuffle(reordered.synapses.begin(), reordered.synapses.end(), random.engine());
        REQUIRE(compile(reordered) == compile(c));  // so that the simulation goes on
        for (auto& row : shuffled) {
            // Ids are 1, 2, ... in the original order.
            for (auto& i : row) i = c.neurons[static_cast<std::size_t>(i)].id - 1;
            std::sort(row.begin(), row.end());
        }
        REQUIRE(shuffled == raster);
    });
}

TEST_CASE("P5: a delay is a chain of neurons") {
    forRandomCircuits([](Circuit c, const Raster& raster, Random&) {
        const auto count = static_cast<std::int32_t>(c.neurons.size());
        std::int32_t id = count;
        std::vector<Synapse> chains;
        for (const Synapse& s : c.synapses) {
            std::int32_t previous = s.from;
            for (int k = 1; k < s.delay; ++k) {
                ++id;
                c.neurons.push_back({.id = id, .position = {id, 0}});
                chains.push_back({previous, id, 1, 1});
                previous = id;
            }
            chains.push_back({previous, s.to, s.weight, 1});
        }
        c.synapses = chains;
        Raster actual = run(c);
        for (auto& row : actual) {
            std::erase_if(row, [&](std::int32_t i) { return i >= count; });
        }
        REQUIRE(actual == raster);
    });
}

TEST_CASE("P6: scaling threshold, leak and incoming weights changes nothing") {
    forRandomCircuits([](Circuit c, const Raster& raster, Random& random) {
        const int factor = random.between(2, 5);
        c.neurons[0].threshold *= factor;
        c.neurons[0].leak *= factor;
        for (Synapse& s : c.synapses) {
            if (s.to == c.neurons[0].id) s.weight *= factor;
        }
        REQUIRE(run(c) == raster);
    });
}

TEST_CASE("P7: with the largest leak a neuron has no memory") {
    forRandomCircuits([](Circuit c, const Raster&, Random&) {
        for (Neuron& n : c.neurons) n.leak = n.threshold - 1;
        const Raster raster = run(c);

        // Larger leaks, which a Circuit does not allow, are equivalent.
        Network network = compile(c);
        for (auto& leak : network.leak) leak = 1'000'000;
        REQUIRE(run(Simulator(network)) == raster);

        // With R = 0 the neuron is a threshold gate.
        const auto fired = [&](int t, std::int32_t id) {
            return t >= 0 && std::ranges::binary_search(raster[static_cast<std::size_t>(t)], id - 1);
        };
        for (const Neuron& n : c.neurons) {
            if (n.refractory > 0) continue;
            for (int t = 0; t < kSteps; ++t) {
                int input = std::ranges::binary_search(n.stimulus, t) ? n.threshold : 0;
                for (const Synapse& s : c.synapses) {
                    if (s.to == n.id && fired(t - s.delay, s.from)) input += s.weight;
                }
                REQUIRE(fired(t, n.id) == (input >= n.threshold));
            }
        }
    });
}

TEST_CASE("P8: without stimuli nothing fires") {
    forRandomCircuits([](Circuit c, const Raster&, Random&) {
        for (Neuron& n : c.neurons) n.stimulus.clear();
        REQUIRE(run(c) == Raster(kSteps));
    });
}
