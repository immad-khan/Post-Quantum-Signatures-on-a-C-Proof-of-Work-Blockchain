#include "pqc/utxo.hpp"

#include "pqc/genesis.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <set>
#include <stdexcept>
#include <utility>

namespace pqc {
namespace {

constexpr std::uint64_t kMaxValue =
    std::numeric_limits<std::uint64_t>::max();

std::uint64_t block_subsidy(
    std::uint64_t height,
    const ChainParameters& parameters) {

    if (parameters.halving_interval == 0) {
        throw std::invalid_argument(
            "Halving interval must not be zero");
    }

    const auto halvings =
        height / parameters.halving_interval;

    if (halvings >= 64) {
        return 0;
    }

    return parameters.initial_block_subsidy >> halvings;
}

bool addition_would_overflow(
    std::uint64_t current,
    std::uint64_t addition) {

    return current > kMaxValue - addition;
}

} // namespace

const char* utxo_error_message(UtxoError error) noexcept {
    switch (error) {
        case UtxoError::kNone:
            return "no error";
        case UtxoError::kInvalidCoinbase:
            return "invalid coinbase arrangement";
        case UtxoError::kEmptyInputs:
            return "transaction has no inputs";
        case UtxoError::kEmptyOutputs:
            return "transaction has no outputs";
        case UtxoError::kDuplicateInput:
            return "transaction repeats an input";
        case UtxoError::kMissingInput:
            return "transaction input is not an existing UTXO";
        case UtxoError::kImmatureCoinbase:
            return "transaction spends an immature coinbase output";
        case UtxoError::kValueOverflow:
            return "transaction value calculation overflows";
        case UtxoError::kOutputsExceedInputs:
            return "transaction outputs exceed its inputs";
        case UtxoError::kDuplicateTransaction:
            return "block contains a duplicate transaction ID";
        case UtxoError::kOutputAlreadyExists:
            return "transaction would overwrite an existing UTXO";
        case UtxoError::kExcessiveCoinbase:
            return "coinbase claims more than subsidy plus fees";
    }

    return "unknown UTXO error";
}

std::size_t UtxoSet::size() const noexcept {
    return coins_.size();
}

bool UtxoSet::contains(const OutPoint& outpoint) const {
    return coins_.find(outpoint) != coins_.end();
}

const Coin* UtxoSet::find(
    const OutPoint& outpoint) const noexcept {

    const auto iterator = coins_.find(outpoint);

    if (iterator == coins_.end()) {
        return nullptr;
    }

    return &iterator->second;
}

UtxoError UtxoSet::validate_spend(
    const Transaction& transaction,
    std::uint64_t spending_height,
    std::uint32_t coinbase_maturity,
    SpendSummary& summary) const {

    summary = {};

    if (transaction.inputs.empty()) {
        return UtxoError::kEmptyInputs;
    }

    if (transaction.outputs.empty()) {
        return UtxoError::kEmptyOutputs;
    }

    for (const auto& output : transaction.outputs) {
        if (addition_would_overflow(
                summary.output_value,
                output.value)) {
            return UtxoError::kValueOverflow;
        }

        summary.output_value += output.value;
    }

    std::set<OutPoint, OutPointLess> seen_inputs;

    for (const auto& input : transaction.inputs) {
        const auto& outpoint = input.previous_output;

        if (!seen_inputs.insert(outpoint).second) {
            return UtxoError::kDuplicateInput;
        }

        const auto iterator = coins_.find(outpoint);

        if (iterator == coins_.end()) {
            return UtxoError::kMissingInput;
        }

        const auto& coin = iterator->second;

        if (coin.coinbase) {
            const bool height_is_valid =
                spending_height >= coin.created_height;

            const bool is_mature =
                height_is_valid &&
                spending_height - coin.created_height >=
                    coinbase_maturity;

            if (!is_mature) {
                return UtxoError::kImmatureCoinbase;
            }
        }

        if (addition_would_overflow(
                summary.input_value,
                coin.output.value)) {
            return UtxoError::kValueOverflow;
        }

        summary.input_value += coin.output.value;
    }

    if (summary.output_value > summary.input_value) {
        return UtxoError::kOutputsExceedInputs;
    }

    summary.fee =
        summary.input_value - summary.output_value;

    return UtxoError::kNone;
}

UtxoError UtxoSet::add_outputs(
    const Transaction& transaction,
    std::uint64_t height,
    bool coinbase) {

    const auto transaction_id = transaction.id();

    for (std::size_t index = 0;
         index < transaction.outputs.size();
         ++index) {

        if (index > std::numeric_limits<std::uint32_t>::max()) {
            return UtxoError::kValueOverflow;
        }

        OutPoint outpoint{
            transaction_id,
            static_cast<std::uint32_t>(index)
        };

        if (contains(outpoint)) {
            return UtxoError::kOutputAlreadyExists;
        }

        coins_.emplace(
            std::move(outpoint),
            Coin{
                transaction.outputs[index],
                height,
                coinbase
            });
    }

    return UtxoError::kNone;
}

UtxoError UtxoSet::apply_block(
    const Block& block,
    std::uint64_t height,
    const ChainParameters& parameters) {

    // Simple atomicity: validate and mutate a temporary copy.
    // RocksDB batches and undo data will replace this later.
    UtxoSet candidate = *this;

    const auto error = candidate.apply_block_in_place(
        block,
        height,
        parameters);

    if (error == UtxoError::kNone) {
        *this = std::move(candidate);
    }

    return error;
}

UtxoError UtxoSet::apply_block_in_place(
    const Block& block,
    std::uint64_t height,
    const ChainParameters& parameters) {

    if (block.transactions.empty() ||
        !is_coinbase_transaction(block.transactions.front())) {
        return UtxoError::kInvalidCoinbase;
    }

    for (std::size_t i = 1;
         i < block.transactions.size();
         ++i) {
        if (is_coinbase_transaction(block.transactions[i])) {
            return UtxoError::kInvalidCoinbase;
        }
    }

    const auto& coinbase = block.transactions.front();

    if (coinbase.outputs.empty()) {
        return UtxoError::kEmptyOutputs;
    }

    std::set<Hash256> block_transaction_ids;
    block_transaction_ids.insert(coinbase.id());

    std::uint64_t coinbase_value = 0;

    for (const auto& output : coinbase.outputs) {
        if (addition_would_overflow(
                coinbase_value,
                output.value)) {
            return UtxoError::kValueOverflow;
        }

        coinbase_value += output.value;
    }

    auto error = add_outputs(coinbase, height, true);

    if (error != UtxoError::kNone) {
        return error;
    }

    std::uint64_t total_fees = 0;

    for (std::size_t i = 1;
         i < block.transactions.size();
         ++i) {

        const auto& transaction = block.transactions[i];

        if (!block_transaction_ids.insert(
                transaction.id()).second) {
            return UtxoError::kDuplicateTransaction;
        }

        SpendSummary summary;

        error = validate_spend(
            transaction,
            height,
            parameters.coinbase_maturity,
            summary);

        if (error != UtxoError::kNone) {
            return error;
        }

        for (const auto& input : transaction.inputs) {
            coins_.erase(input.previous_output);