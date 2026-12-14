#pragma once

#include "pqc/blockchain.hpp"
#include "pqc/signature.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace pqc {

enum class WalletError {
    kNone,
    kInsufficientFunds,
    kInvalidAmount,
    kNoSpendableOutputs,
    kUnsupportedScheme
};

[[nodiscard]] const char* wallet_error_message(
    WalletError error) noexcept;

struct WalletUtxo {
    OutPoint outpoint;
    TransactionOutput output;
    std::uint64_t created_height = 0;
    bool coinbase = false;
};

struct BuildTransactionResult {
    WalletError error = WalletError::kNone;
    std::optional<Transaction> transaction;
    std::uint64_t total_input = 0;
    std::uint64_t total_output = 0;
    std::uint64_t fee = 0;
};

class Wallet {
public:
    explicit Wallet(
        ChainParameters parameters = demo_chain_parameters());

    // Creates a new key and returns its address.
    Hash256 create_address();

    [[nodiscard]] std::size_t key_count() const noexcept;

    // Returns all mature UTXOs currently controlled by this wallet.
    [[nodiscard]] std::vector<WalletUtxo> spendable_utxos(
        const Blockchain& chain) const;

    [[nodiscard]] std::uint64_t spendable_balance(
        const Blockchain& chain) const;

    // Builds and signs a one-payment transaction.
    // fee is an absolute amount in base units, not fee-per-byte.
    // Change, if any, returns to an internal wallet address.
    [[nodiscard]] BuildTransactionResult build_payment(
        const Blockchain& chain,
        const Hash256& destination,
        std::uint64_t amount,
        std::uint64_t fee,
        std::uint32_t lock_time = 0) const;

private:
    struct OwnedKey {
        KeyPair keys;
        Hash256 address;
    };

    [[nodiscard]] const OwnedKey* find_owner(
        const Hash256& address) const;

    ChainParameters parameters_;
    std::unique_ptr<SignatureScheme> scheme_;
    std::vector<OwnedKey> keys_;
};

} // namespace pqc