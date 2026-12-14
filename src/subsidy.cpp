#include "pqc/subsidy.hpp"

#include <limits>
#include <stdexcept>

namespace pqc {

std::uint64_t calculate_block_subsidy(
    std::uint64_t height,
    const ChainParameters& parameters) {

    if (parameters.halving_interval == 0) {
        throw std::invalid_argument(
            "Block-subsidy halving interval cannot be zero");
    }

    const auto halvings =
        height / parameters.halving_interval;

    // Avoid shifting a uint64 by 64 or more bits.
    if (halvings >= 64) {
        return 0;
    }

    return parameters.initial_block_subsidy >> halvings;
}

bool is_valid_coinbase_amount(
    const Block& block,
    std::uint64_t height,
    std::uint64_t total_fees,
    const ChainParameters& parameters) {

    if (block.transactions.empty()) {
        return false;
    }

    const auto& coinbase = block.transactions.front();

    std::uint64_t coinbase_total = 0;

    for (const auto& output : coinbase.outputs) {
        if (output.value >
            std::numeric_limits<std::uint64_t>::max() -
                coinbase_total) {
            return false;
        }

        coinbase_total += output.value;
    }

    const auto subsidy =
        calculate_block_subsidy(height, parameters);

    // Written this way to avoid overflow in subsidy + total_fees.
    if (coinbase_total <= subsidy) {
        return true;
    }

    return coinbase_total - subsidy <= total_fees;
}

} // namespace pqc