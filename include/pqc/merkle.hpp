#pragma once

#include "pqc/types.hpp"

#include <span>

namespace pqc {

// Calculates a Merkle root from transaction IDs or other 32-byte leaves.
// Empty input returns a zero hash. One input is returned unchanged.
[[nodiscard]] Hash256 calculate_merkle_root(
    std::span<const Hash256> leaves);

} // namespace pqc