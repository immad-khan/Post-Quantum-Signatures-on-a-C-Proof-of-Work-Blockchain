#pragma once

#include "pqc/block_header.hpp"
#include "pqc/types.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace pqc {

// Targets are stored as unsigned 256-bit big-endian byte arrays.
using Target256 = std::array<Byte, 32>;

// Returns std::nullopt for a zero, negative, overflowing,
// or otherwise invalid compact target.
[[nodiscard]] std::optional<Target256> decode_compact_target(
    std::uint32_t bits) noexcept;

// Compares the raw hash and target as big-endian integers.
[[nodiscard]] bool hash_meets_target(
    const Hash256& hash,
    const Target256& target) noexcept;

// Checks both the compact target and the header's SHA256d hash.
[[nodiscard]] bool has_valid_proof_of_work(
    const BlockHeader& header);

// Searches from the supplied nonce, inclusive.
// The caller's header is not modified because the header is passed by value.
// Returns std::nullopt if max_attempts is exhausted.
// Throws std::invalid_argument for an invalid compact target.
[[nodiscard]] std::optional<BlockHeader> mine_block_header(
    BlockHeader header,
    std::uint64_t max_attempts);

} // namespace pqc