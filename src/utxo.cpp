#include "pqc/utxo.hpp"

#include "pqc/genesis.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <set>
#include <utility>

namespace pqc {
namespace {

constexpr std::uint64_t kMaxValue =
    std::numeric_limits<std::uint64_t>::max();

bool addition_would_overflow(
    std::uint64_t current,
    std::uint64_t addition) {
    return current > kMaxValue - addition;
}

} // namespace

const char* utxo_error_message(UtxoError error) noexcept {
    switch (error) {
        case UtxoError::kNone: return "no error";
        case UtxoError::kInvalidCoinbase: return "invalid coinbase arrangement";
        case UtxoError::kEmptyInputs: return "transaction has no inputs";
        case UtxoError::kEmptyOutputs: return "transaction has no outputs";
        case UtxoError::kDuplicateInput: return "transaction repeats an input";
        case UtxoError::kMissingInput: return "transaction input is not an existing UTXO";
        case UtxoError::kImmatureCoinbase: return "transaction spends an immature coinbase output";
        case UtxoError::kValueOverflow: return "transaction value calculation overflows";
        case UtxoError::kOutputsExceedInputs: return "transaction outputs exceed its inputs";
        case UtxoError::kDuplicateTransaction: return "block contains a duplicate transaction ID";
        case UtxoError::kOutputAlreadyExists: return "transaction would overwrite an existing UTXO";
        case UtxoError::kExcessiveCoinbase: return "coinbase claims more than subsidy plus fees";
        case UtxoError::kZeroOutputValue: return "transaction contains a zero-valued output";
    }
    return "unknown UTXO error";
}

std::size_t UtxoSet::size() const noexcept { return coins_.size(); }

bool UtxoSet::contains(const OutPoint& outpoint) const {
    return coins_.find(outpoint) != coins_.end();
}

const UtxoEntry* UtxoSet::find(const OutPoint& outpoint) const noexcept {
    const auto iterator = coins_.find(outpoint);
    return iterator == coins_.end() ? nullptr : &iterator->second;
}

UtxoError UtxoSet::validate_spend(
    const Transaction& transaction,
    std::uint64_t spending_height,
    std::uint32_t coinbase_maturity,
    SpendSummary& summary) const {
    summary = {};
    if (transaction.inputs.empty()) return UtxoError::kEmptyInputs;
    if (transaction.outputs.empty()) return UtxoError::kEmptyOutputs;

    for (const auto& output : transaction.outputs) {
        if (output.value == 0) return UtxoError::kZeroOutputValue;
        if (addition_would_overflow(summary.output_value, output.value)) {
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
        if (iterator == coins_.end()) return UtxoError::kMissingInput;

        const auto& coin = iterator->second;
        if (coin.coinbase &&
            (spending_height < coin.created_height ||
             spending_height - coin.created_height < coinbase_maturity)) {
            return UtxoError::kImmatureCoinbase;
        }

        if (addition_would_overflow(summary.input_value, coin.output.value)) {
            return UtxoError::kValueOverflow;
        }
        summary.input_value += coin.output.value;
    }

    if (summary.output_value > summary.input_value) {
        return UtxoError::kOutputsExceedInputs;
    }
    summary.fee = summary.input_value - summary.output_value;
    return UtxoError::kNone;
}

UtxoError UtxoSet::add_outputs(
    const Transaction& transaction,
    std::uint64_t height,
    bool coinbase) {
    const auto transaction_id = transaction.id();
    for (std::size_t index = 0; index < transaction.outputs.size(); ++index) {
        if (index > std::numeric_limits<std::uint32_t>::max()) {
            return UtxoError::kValueOverflow;
        }
        OutPoint outpoint{transaction_id, static_cast<std::uint32_t>(index)};
        if (contains(outpoint)) return UtxoError::kOutputAlreadyExists;
        coins_.emplace(
            outpoint,
            Coin{transaction.outputs[index], height, coinbase});
    }
    return UtxoError::kNone;
}

UtxoError UtxoSet::apply_block_in_place(
    const Block& block,
    std::uint64_t height,
    const ChainParameters& parameters) {
    if (block.transactions.empty() ||
        !is_coinbase_transaction(block.transactions.front())) {
        return UtxoError::kInvalidCoinbase;
    }
    for (std::size_t i = 1; i < block.transactions.size(); ++i) {
        if (is_coinbase_transaction(block.transactions[i])) {
            return UtxoError::kInvalidCoinbase;
        }
    }

    const auto& coinbase = block.transactions.front();
    if (coinbase.outputs.empty()) return UtxoError::kEmptyOutputs;

    std::set<Hash256> transaction_ids{coinbase.id()};
    std::uint64_t coinbase_value = 0;
    for (const auto& output : coinbase.outputs) {
        if (output.value == 0) return UtxoError::kZeroOutputValue;
        if (addition_would_overflow(coinbase_value, output.value)) {
            return UtxoError::kValueOverflow;
        }
        coinbase_value += output.value;
    }

    auto error = add_outputs(coinbase, height, true);
    if (error != UtxoError::kNone) return error;

    std::uint64_t total_fees = 0;
    for (std::size_t i = 1; i < block.transactions.size(); ++i) {
        const auto& transaction = block.transactions[i];
        if (!transaction_ids.insert(transaction.id()).second) {
            return UtxoError::kDuplicateTransaction;
        }

        SpendSummary summary;
        error = validate_spend(
            transaction, height, coinbase_maturity_, summary);
        if (error != UtxoError::kNone) return error;

        for (const auto& input : transaction.inputs) {
            coins_.erase(input.previous_output);
        }
        error = add_outputs(transaction, height, false);
        if (error != UtxoError::kNone) return error;
        if (addition_would_overflow(total_fees, summary.fee)) {
            return UtxoError::kValueOverflow;
        }
        total_fees += summary.fee;
    }

    if (coinbase_value > parameters.initial_block_subsidy ||
        total_fees > kMaxValue - parameters.initial_block_subsidy ||
        coinbase_value > parameters.initial_block_subsidy + total_fees) {
        return UtxoError::kExcessiveCoinbase;
    }
    return UtxoError::kNone;
}

UtxoError UtxoSet::connect_block(
    const Block& block,
    std::uint64_t height,
    UtxoUndo& undo) {
    UtxoSet candidate = *this;
    ChainParameters parameters;
    parameters.coinbase_maturity = coinbase_maturity_;

    const auto error = candidate.apply_block_in_place(block, height, parameters);
    if (error != UtxoError::kNone) {
        undo = {};
        return error;
    }

    undo = {};
    for (const auto& [outpoint, coin] : coins_) {
        if (!candidate.contains(outpoint)) {
            undo.spent.emplace_back(outpoint, coin);
        }
    }
    for (const auto& [outpoint, coin] : candidate.coins_) {
        static_cast<void>(coin);
        if (!contains(outpoint)) undo.created.push_back(outpoint);
    }
    *this = std::move(candidate);
    return UtxoError::kNone;
}

void UtxoSet::disconnect_tip(const UtxoUndo& undo) {
    for (const auto& outpoint : undo.created) coins_.erase(outpoint);
    for (auto iterator = undo.spent.rbegin();
         iterator != undo.spent.rend(); ++iterator) {
        coins_.insert(*iterator);
    }
}

UtxoError UtxoSet::apply_block(
    const Block& block,
    std::uint64_t height,
    const ChainParameters& parameters) {
    UtxoSet candidate = *this;
    candidate.coinbase_maturity_ = parameters.coinbase_maturity;
    const auto error = candidate.apply_block_in_place(block, height, parameters);
    if (error == UtxoError::kNone) *this = std::move(candidate);
    return error;
}

} // namespace pqc
