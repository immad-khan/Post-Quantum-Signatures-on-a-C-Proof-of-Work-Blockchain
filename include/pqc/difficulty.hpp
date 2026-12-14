#pragma once

#include "pqc/pow.hpp"

#include <cstdint>
#include <optional>

namespace pqc {

// Converts a nonzero 256-bit target to compact representation.
// Encoding can discard low-order precision, as compact targets do.
[[nodiscard]] std::optional<std::uint32_t> encode_compact_target(
    const Target256& target) noexcept;

// Returns the next compact difficulty, or nullopt for invalid inputs.
// Throws std::runtime_error if OpenSSL arithmetic fails.
[[nodiscard]] std::optional<std::uint32_t>
calculate_retargeted_difficulty(
    std::uint32_t previous_bits,
    std::uint64_t actual_timespan,
    std::uint64_t expected_timespan,
    std::uint32_t pow_limit_bits);

} // namespace pqc