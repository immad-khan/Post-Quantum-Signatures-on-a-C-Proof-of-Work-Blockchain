#pragma once

#include "pqc/block.hpp"
#include "pqc/chain_params.hpp"
#include "pqc/transaction.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace pqc {

struct OutPointLess {
    bool operator()(
        const OutPoint& left,
        const OutPoint& right) const noexcept {

        if (left.transaction_id < right.transaction_id) {
            return true;
        }

        if (right.transaction_id < left.transaction_id) {
            return false;
        }

        return left.output_index < right.output_index;
    }
};

struct Coin {
    TransactionOutput output;
    std::uint64_t created_height = 0;
    bool coinbase = false;
};

using UtxoEntry = Coin;

struct UtxoUndo {
    std::vector<std::pair<OutPoint, Coin>> spent;
    std::vector<OutPoint> created;

    [[nodiscard]] bool empty() const noexcept {
        return spent.empty() && created.empty();
    }

    void clear() noexcept {
        spent.clear();
        created.clear();
    }
};

enum class UtxoError {
    kNone,
    kEmptyBlock,
    kInvalidCoinbasePlacement,
    kInvalidCoinbase = kInvalidCoinbasePlacement,
    kEmptyInputs,
    kEmptyOutputs,
    kDuplicateInput,
    kMissingInput,
    kMissingOutput = kMissingInput,
    kImmatureCoinbase,
    kValueOverflow,
    kOutputsExceedInputs,
    kDuplicateTransaction,
    kOutputAlreadyExists,
    kExcessiveCoinbase,
    kZeroOutputValue,
    kAuthorizationFailed
};

[[nodiscard]] const char* utxo_error_message(
    UtxoError error) noexcept;

struct SpendSummary {
    std::uint64_t input_value = 0;
    std::uint64_t output_value = 0;
    std::uint64_t fee = 0;
};

class UtxoSet {
public:
    explicit UtxoSet(std::uint32_t coinbase_maturity = 10)
        : coinbase_maturity_(coinbase_maturity) {}

    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] bool contains(const OutPoint& outpoint) const;

    // The returned pointer is invalidated by subsequent UTXO mutations.
    [[nodiscard]] const UtxoEntry* find(
        const OutPoint& outpoint) const noexcept;

    [[nodiscard]] UtxoError connect_block(
        const Block& block,
        std::uint64_t height,
        const ChainParameters& parameters,
        UtxoUndo& undo,
        std::uint64_t* total_fees = nullptr);

    void disconnect_tip(const UtxoUndo& undo);

    // Validates accounting and availability, but not signatures.
    [[nodiscard]] UtxoError validate_spend(
        const Transaction& transaction,
        std::uint64_t spending_height,
        std::uint32_t coinbase_maturity,
        SpendSummary& summary) const;

    // Applies the whole block atomically.
    // A failure leaves this UTXO set unchanged.
    [[nodiscard]] UtxoError apply_block(
        const Block& block,
        std::uint64_t height,
        const ChainParameters& parameters);

private:
    [[nodiscard]] UtxoError apply_transaction(
        const Transaction& transaction,
        std::uint64_t height,
        bool is_coinbase,
        const ChainParameters& parameters,
        UtxoUndo& undo,
        std::uint64_t& transaction_fee);

    [[nodiscard]] UtxoError add_outputs(
        const Transaction& transaction,
        std::uint64_t height,
        bool coinbase);

    std::map<OutPoint, Coin, OutPointLess> coins_;
    std::uint32_t coinbase_maturity_;
};

} // namespace pqc
