#include "core/hex.h"

#include <numbers>

namespace hexaxon {

Point toPlane(Hex hex) {
    return {hex.q + hex.r / 2.0, hex.r * std::numbers::sqrt3 / 2.0};
}

}  // namespace hexaxon
