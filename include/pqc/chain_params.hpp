#pragma once

#include "pqc/types.hpp"

#include <cstdint>
using namespace std;

namespace pqc {

struct ChainParameters {
    // Domain-separated identifier included in signed messages later.
    Hash256 chain_id{};
    // Destination used by the deterministic genesis coinbase.
    // Zero means use the built-in demonstration destination.
    Hash256 genesis_destination_override{};

    uint64_t target_block_time_seconds = 10;
    uint32_t difficulty_adjustment_interval = 20;
    uint32_t max_block_size_bytes = 1'000'000;
    uint32_t max_future_block_time_seconds = 7'200;

    // Easy difficulty for local development, not production security.
    uint32_t initial_difficulty_bits = 0x2000ffffU;
    // Maximum permitted target: targets above this are considered too easy.
    std::uint32_t pow_limit_bits = 0x207fffffU;

    uint64_t initial_block_subsidy = 5'000'000'000; // 50 coins
    uint32_t halving_interval = 10'000;
    uint32_t coinbase_maturity = 10;
};

// Returns parameters for a fresh local demonstration chain.
[[nodiscard]] ChainParameters demo_chain_parameters();

} // namespace pqc
