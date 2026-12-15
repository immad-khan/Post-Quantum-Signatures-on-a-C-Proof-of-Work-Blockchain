#include "pqc/utxo.hpp"

#include "pqc/genesis.hpp"
#include "pqc/transaction_auth.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <set>
#include <utility>

namespace pqc {
namespace {
constexpr std::uint64_t kMaxValue = std::numeric_limits<std::uint64_t>::max();

bool addition_would_overflow(std::uint64_t a, std::uint64_t b) {
    return a > kMaxValue - b;
}
} // namespace

const char* utxo_error_message(UtxoError error) noexcept {
    switch (error) {
        case UtxoError::kNone: return "no error";
        case UtxoError::kEmptyBlock: return "block contains no transactions";
        case UtxoError::kInvalidCoinbasePlacement: return "invalid coinbase placement";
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
        case UtxoError::kAuthorizationFailed: return "transaction input authorization failed";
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
        if (!seen_inputs.insert(outpoint).second) return UtxoError::kDuplicateInput;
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
        coins_.emplace(outpoint, Coin{transaction.outputs[index], height, coinbase});
    }
    return UtxoError::kNone;
}

UtxoError UtxoSet::apply_transaction(
    const Transaction& transaction,
    std::uint64_t height,
    bool is_coinbase,
    const ChainParameters& parameters,
    UtxoUndo& undo,
    std::uint64_t& transaction_fee) {
    transaction_fee = 0;

    if (is_coinbase) {
        if (!is_coinbase_transaction(transaction) || transaction.outputs.empty()) {
            return UtxoError::kInvalidCoinbasePlacement;
        }
        for (const auto& output : transaction.outputs) {
            if (output.value == 0) return UtxoError::kZeroOutputValue;
        }
        const auto error = add_outputs(transaction, height, true);
        if (error != UtxoError::kNone) return error;
        for (std::size_t index = 0; index < transaction.outputs.size(); ++index) {
            undo.created.push_back(OutPoint{
                transaction.id(), static_cast<std::uint32_t>(index)});
        }
        return UtxoError::kNone;
    }

    if (transaction.inputs.empty()) return UtxoError::kEmptyInputs;
    if (transaction.outputs.empty()) return UtxoError::kEmptyOutputs;

    SpendSummary summary;
    for (const auto& output : transaction.outputs) {
        if (output.value == 0) return UtxoError::kZeroOutputValue;
        if (addition_would_overflow(summary.output_value, output.value)) {
            return UtxoError::kValueOverflow;
        }
        summary.output_value += output.value;
    }

    std::set<OutPoint, OutPointLess> seen_inputs;
    for (std::size_t input_index = 0;
         input_index < transaction.inputs.size();
         ++input_index) {
        const auto& input = transaction.inputs[input_index];
        const auto& outpoint = input.previous_output;
        if (!seen_inputs.insert(outpoint).second) return UtxoError::kDuplicateInput;
        const auto iterator = coins_.find(outpoint);
        if (iterator == coins_.end()) return UtxoError::kMissingInput;
        const auto& coin = iterator->second;

        const auto authorization = verify_transaction_input_authorization(
            parameters, transaction, input_index, coin.output);
        if (authorization != AuthorizationError::kNone) {
            return UtxoError::kAuthorizationFailed;
        }

        if (coin.coinbase &&
            (height < coin.created_height ||
             height - coin.created_height < coinbase_maturity_)) {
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

    for (const auto& input : transaction.inputs) {
        const auto iterator = coins_.find(input.previous_output);
        if (iterator == coins_.end()) return UtxoError::kMissingInput;
        const auto created = std::find(
            undo.created.begin(), undo.created.end(), input.previous_output);
        if (created == undo.created.end()) {
            undo.spent.emplace_back(iterator->first, iterator->second);
        } else {
            undo.created.erase(created);
        }
        coins_.erase(iterator);
    }

    error = add_outputs(transaction, height, false);
    if (error != UtxoError::kNone) return error;
    for (std::size_t index = 0; index < transaction.outputs.size(); ++index) {
        undo.created.push_back(OutPoint{
            transaction.id(), static_cast<std::uint32_t>(index)});
    }
    transaction_fee = summary.fee;
    return UtxoError::kNone;
}

UtxoError UtxoSet::connect_block(
    const Block& block,
    std::uint64_t height,
    const ChainParameters& parameters,
    UtxoUndo& undo,
    std::uint64_t* total_fees) {
    undo.clear();
    if (total_fees) *total_fees = 0;
    if (block.transactions.empty()) return UtxoError::kEmptyBlock;
    if (!is_coinbase_transaction(block.transactions.front())) {
        return UtxoError::kInvalidCoinbasePlacement;
    }
    for (std::size_t i = 1; i < block.transactions.size(); ++i) {
        if (is_coinbase_transaction(block.transactions[i])) {
            return UtxoError::kInvalidCoinbasePlacement;
        }
    }

    UtxoSet working = *this;
    UtxoUndo working_undo;
    std::uint64_t working_fees = 0;
    std::set<Hash256> transaction_ids;
    for (std::size_t i = 0; i < block.transactions.size(); ++i) {
        if (!transaction_ids.insert(block.transactions[i].id()).second) {
            return UtxoError::kDuplicateTransaction;
        }

        std::uint64_t transaction_fee = 0;
        const auto error = working.apply_transaction(
            block.transactions[i], height, i == 0, parameters,
            working_undo, transaction_fee);
        if (error != UtxoError::kNone) return error;
        if (transaction_fee > kMaxValue - working_fees) {
            return UtxoError::kValueOverflow;
        }
        working_fees += transaction_fee;
    }
    *this = std::move(working);
    undo = std::move(working_undo);
    if (total_fees) *total_fees = working_fees;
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
    UtxoUndo undo;
    const auto error = candidate.connect_block(block, height, parameters, undo);
    if (error == UtxoError::kNone) *this = std::move(candidate);
    return error;
}

} // namespace pqc
