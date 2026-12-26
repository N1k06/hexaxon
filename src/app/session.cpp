#include "app/session.h"

#include <algorithm>
#include <utility>

namespace hexaxon {

namespace {

constexpr std::int64_t kSnapshotInterval = 100;
// 80 MB. Only huge, very active networks remember less than kHistory steps.
constexpr std::size_t kMaxStoredSpikes = 20'000'000;

const std::vector<std::int32_t> kNone;

bool contains(const std::vector<std::int32_t>& sorted, std::int32_t value) {
    return std::binary_search(sorted.begin(), sorted.end(), value);
}

}  // namespace

Session::Session(Network network) : simulator_(std::move(network)) {
    const auto& delays = simulator_.network().delay;
    const auto longest = std::max_element(delays.begin(), delays.end());
    recent_.resize(1 + (longest == delays.end() ? 1 : static_cast<std::size_t>(*longest)));
    potentialBefore_ = simulator_.potential();
}

void Session::step() {
    const std::int64_t t = simulator_.time();
    if (t == known()) remember();
    if (const auto it = impulses_.find(t); it != impulses_.end()) {
        for (const std::int32_t neuron : it->second) simulator_.pulse(neuron);
    }
    potentialBefore_ = simulator_.potential();
    simulator_.step();
    recent_[static_cast<std::size_t>(t) % recent_.size()] = simulator_.spikes();
    if (t == known()) {
        steps_.push_back(simulator_.spikes());
        storedSpikes_ += simulator_.spikes().size();
        forgetOldest();
    }
}

void Session::remember() {
    const std::int64_t t = simulator_.time();
    if (t % kSnapshotInterval != 0) return;
    if (!snapshots_.empty() && snapshots_.back().time == t) return;
    snapshots_.push_back({t, simulator_.potential(), simulator_.refractory()});
}

void Session::forgetOldest() {
    // trace() needs a snapshot before the raster, and the spikes that were
    // travelling at that time.
    const auto kept = static_cast<std::size_t>(kHistory + kSnapshotInterval + memory());
    while (steps_.size() > kept || (storedSpikes_ > kMaxStoredSpikes && steps_.size() > 1)) {
        storedSpikes_ -= steps_.front().size();
        steps_.pop_front();
        ++base_;
    }
    while (!snapshots_.empty() && base_ > 0 && snapshots_.front().time < base_ + memory()) {
        snapshots_.pop_front();
    }
}

void Session::pulse(std::int32_t neuron) {
    const std::int64_t t = nextStep();
    if (!impulses_[t].insert(neuron).second) return;
    impulses_.erase(impulses_.upper_bound(t), impulses_.end());
    while (known() > t && !steps_.empty()) {
        storedSpikes_ -= steps_.back().size();
        steps_.pop_back();
    }
    while (!snapshots_.empty() && snapshots_.back().time > t) snapshots_.pop_back();
}

void Session::goTo(std::int64_t step) {
    target_ = step;
    if (step >= lastStep()) return;
    simulator_ = Simulator(simulator_.network());
    for (auto& spikes : recent_) spikes.clear();
    potentialBefore_ = simulator_.potential();
}

const std::vector<std::int32_t>& Session::firedBefore(std::int64_t age) const {
    const std::int64_t t = lastStep() - age;
    if (t < 0 || age < 0 || age > memory()) return kNone;
    return recent_[static_cast<std::size_t>(t) % recent_.size()];
}

std::vector<std::int64_t> Session::sinceSpike() const {
    std::vector<std::int64_t> since(simulator_.potential().size(), memory() + 1);
    for (std::int64_t age = memory(); age >= 0; --age) {
        for (const std::int32_t source : firedBefore(age)) since[static_cast<std::size_t>(source)] = age;
    }
    return since;
}

std::int64_t Session::firstKnown() const {
    return std::max(base_, known() - kHistory);
}

const std::vector<std::int32_t>& Session::spikesAt(std::int64_t step) const {
    if (step < base_ || step >= known()) return kNone;
    return steps_[static_cast<std::size_t>(step - base_)];
}

bool Session::hasStimulus(std::int32_t neuron, std::int64_t step) const {
    if (step > INT32_MAX) return false;
    const auto& stimulus = simulator_.network().stimulus;
    return std::binary_search(stimulus.begin(), stimulus.end(),
                              Network::Pulse{static_cast<std::int32_t>(step), neuron});
}

bool Session::hasImpulse(std::int32_t neuron, std::int64_t step) const {
    const auto it = impulses_.find(step);
    return it != impulses_.end() && it->second.contains(neuron);
}

std::vector<TracePoint> Session::trace(std::int32_t neuron, std::int64_t first,
                                       std::int64_t last) const {
    last = std::min(last, known() - 1);
    // The last snapshot not after `first`, or else the oldest one.
    auto start = std::find_if(snapshots_.rbegin(), snapshots_.rend(),
                              [&](const Snapshot& s) { return s.time <= first; });
    if (start == snapshots_.rend()) {
        if (snapshots_.empty()) return {};
        --start;
    }

    const Network& network = simulator_.network();
    const auto i = static_cast<std::size_t>(neuron);
    struct Incoming {
        std::int32_t source, weight, delay;
    };
    std::vector<Incoming> incoming;
    for (std::size_t source = 0; source < network.size(); ++source) {
        for (std::size_t k = network.firstSynapse[source]; k < network.firstSynapse[source + 1]; ++k) {
            if (network.target[k] == neuron) {
                incoming.push_back({static_cast<std::int32_t>(source), network.weight[k], network.delay[k]});
            }
        }
    }

    std::vector<TracePoint> points;
    std::int32_t potential = start->potential[i];
    std::int32_t refractory = start->refractory[i];
    for (std::int64_t t = start->time; t <= last; ++t) {
        std::int64_t input = 0;
        for (const Incoming& s : incoming) {
            if (contains(spikesAt(t - s.delay), s.source)) input += s.weight;
        }
        if (hasStimulus(neuron, t) || hasImpulse(neuron, t)) input += network.threshold[i];
        const NeuronStep result = advance(network.threshold[i], network.refractory[i],
                                          network.leak[i], input, potential, refractory);
        if (t >= first) points.push_back({t, result.reached, result.spike});
    }
    return points;
}

std::optional<Cause> Session::explain(std::int32_t neuron) const {
    if (!contains(simulator_.spikes(), neuron)) return std::nullopt;
    const Network& network = simulator_.network();
    const auto i = static_cast<std::size_t>(neuron);
    const std::int64_t t = lastStep();

    Cause cause;
    cause.kept = std::max(0, potentialBefore_[i] - network.leak[i]);
    cause.stimulus = hasStimulus(neuron, t);
    cause.impulse = !cause.stimulus && hasImpulse(neuron, t);
    cause.total = cause.kept;
    if (cause.stimulus || cause.impulse) cause.total += network.threshold[i];
    for (std::size_t source = 0; source < network.size(); ++source) {
        for (std::size_t k = network.firstSynapse[source]; k < network.firstSynapse[source + 1]; ++k) {
            if (network.target[k] != neuron) continue;
            const auto index = static_cast<std::int32_t>(source);
            if (!contains(firedBefore(network.delay[k]), index)) continue;
            cause.inputs.push_back({index, network.weight[k], t - network.delay[k]});
            cause.total += network.weight[k];
        }
    }
    return cause;
}

}  // namespace hexaxon
