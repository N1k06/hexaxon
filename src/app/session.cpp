#include "app/session.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace hexaxon {

Session::Session(Network network) : simulator_(std::move(network)) {
    const auto& delays = simulator_.network().delay;
    const auto longest = std::max_element(delays.begin(), delays.end());
    recent_.resize(longest == delays.end() ? 1 : static_cast<std::size_t>(*longest));
}

void Session::step() {
    simulator_.step();
    recent_[static_cast<std::size_t>(lastStep()) % recent_.size()] = simulator_.spikes();
}

const std::vector<std::int32_t>& Session::firedBefore(std::int64_t age) const {
    static const std::vector<std::int32_t> none;
    const std::int64_t t = lastStep() - age;
    if (t < 0 || age < 0 || age >= memory()) return none;
    return recent_[static_cast<std::size_t>(t) % recent_.size()];
}

}  // namespace hexaxon
