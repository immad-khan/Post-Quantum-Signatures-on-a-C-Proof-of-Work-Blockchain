#pragma once

#include "pqc/block.hpp"
#include "pqc/chain_params.hpp"

#include <cstdint>

namespace pqc {

// Throws std::invalid_argument if the halving interval is zero.
[[nodiscard]] std::uint64_t calculate_block_subsidy(
    std::uint64_t height,
    const ChainParameters& parameters);

// Checks that the coinbase's total output value does not exceed
// subsidy + fees. Overflow and malformed empty blocks return false.
[[nodiscard]] bool is_valid_coinbase_amount(
    const Block& block,
    std::uint64_t height,
    std::uint64_t total_fees,
    const ChainParameters& parameters);

} // namespace pqc