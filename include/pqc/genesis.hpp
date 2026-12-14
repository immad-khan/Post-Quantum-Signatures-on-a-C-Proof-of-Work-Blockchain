#pragma once

#include "pqc/block.hpp"
#include "pqc/chain_params.hpp"

#include <cstdint>
#include <limits>

namespace pqc {

inline constexpr std::uint32_t kCoinbaseOutputIndex =
    std::numeric_limits<std::uint32_t>::max();

inline constexpr std::uint64_t kGenesisTimestamp = 1'700'000'000;

// Structural coinbase identification, not full transaction validation.
[[nodiscard]] bool is_coinbase_transaction(
    const Transaction& transaction) noexcept;

[[nodiscard]] Bytes coinbase_height_commitment(
    std::uint64_t height);

[[nodiscard]] bool coinbase_has_height_commitment(
    const Transaction& transaction,
    std::uint64_t expected_height);

[[nodiscard]] Transaction make_coinbase_transaction(
    std::uint64_t value,
    const Hash256& destination,
    std::uint64_t height = 0);

// Fixed demonstration destination for the genesis coinbase.
[[nodiscard]] Hash256 genesis_destination();

// Constructs and mines the deterministic demonstration genesis block.
// Throws std::runtime_error if mining exceeds its fixed attempt limit.
[[nodiscard]] Block create_genesis_block(
    const ChainParameters& parameters);

} // namespace pqc
