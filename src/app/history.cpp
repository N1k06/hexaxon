#include "app/history.h"

#include <utility>

namespace hexaxon {

namespace {

std::optional<Circuit> exchange(std::vector<Circuit>& from, std::vector<Circuit>& to,
                                const Circuit& current) {
    if (from.empty()) return std::nullopt;
    Circuit circuit = std::move(from.back());
    from.pop_back();
    to.push_back(current);
    return circuit;
}

}  // namespace

void History::record(Circuit before) {
    future_.clear();
    past_.push_back(std::move(before));
    if (past_.size() > kLimit) past_.erase(past_.begin());
}

std::optional<Circuit> History::undo(const Circuit& current) {
    return exchange(past_, future_, current);
}

std::optional<Circuit> History::redo(const Circuit& current) {
    return exchange(future_, past_, current);
}

}  // namespace hexaxon
