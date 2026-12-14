#include "pqc/wallet.hpp"

#include "pqc/transaction_auth.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace pqc {

const char* wallet_error_message(WalletError error) noexcept {
    switch (error) {
        case WalletError::kNone:
            return "no error";
        case WalletError::kInsufficientFunds:
            return "wallet has insufficient spendable funds";
        case WalletError::kInvalidAmount:
            return "payment amount or fee is invalid";
        case WalletError::kNoSpendableOutputs:
            return "wallet has no spendable outputs";
        case WalletError::kUnsupportedScheme:
            return "wallet signature scheme is unsupported";
    }

    return "unknown wallet error";
}

Wallet::Wallet(ChainParameters parameters)
    : parameters_(std::move(parameters)),
      scheme_(make_signature_scheme(SchemeId::kSecp256k1)) {

    if (!scheme_) {
        throw std::runtime_error(
            "secp256k1 wallet support is unavailable");
    }
}

Hash256 Wallet::create_address() {
    OwnedKey owned;
    owned.keys = scheme_->generate();
    owned.address = address_from_public_key(
        scheme_->id(),
        owned.keys.public_key);

    const auto address = owned.address;
    keys_.push_back(std::move(owned));

    return address;
}

std::size_t Wallet::key_count() const noexcept {
    return keys_.size();
}

const Wallet::OwnedKey* Wallet::find_owner(
    const Hash256& address) const {

    const auto iterator = std::find_if(
        keys_.begin(),
        keys_.end(),
        [&](const OwnedKey& owned) {
            return owned.address == address;
        });

    return iterator == keys_.end() ? nullptr : &*iterator;
}

std::vector<WalletUtxo> Wallet::spendable_utxos(
    const Blockchain& chain) const {

    std::vector<WalletUtxo> result;

    // Scanning active-chain transactions is simple and adequate for the
    // initial prototype. A persistent address index can replace this later.
    for (std::size_t height = 0;
         height <= chain.height();
         ++height) {

        const auto& block = chain.block_at(height);

        for (std::size_t transaction_index = 0;
             transaction_index < block.transactions.size();
             ++transaction_index) {

            const auto& transaction =
                block.transactions[transaction_index];

            const auto transaction_id = transaction.id();

            for (std::size_t output_index = 0;
                 output_index < transaction.outputs.size();
                 ++output_index) {

                const auto& output =
                    transaction.outputs[output_index];

                if (!find_owner(output.address)) {
                    continue;
                }

                const OutPoint outpoint{
                    transaction_id,
                    static_cast<std::uint32_t>(output_index)
                };

                const auto* entry = chain.find_utxo(outpoint);

                if (!entry) {
                    continue; // Already spent.
                }

                if (entry->coinbase &&
                    chain.height() + 1 <
                        entry->created_height +
                            chain.parameters().coinbase_maturity) {
                    continue; // Not mature for the next block.
                }

                result.push_back(WalletUtxo{
                    outpoint,
                    entry->output,
                    entry->created_height,
                    entry->coinbase
                });
            }
        }
    }

    return result;
}

std::uint64_t Wallet::spendable_balance(
    const Blockchain& chain) const {

    std::uint64_t balance = 0;

    for (const auto& utxo : spendable_utxos(chain)) {
        if (utxo.output.value >
            std::numeric_limits<std::uint64_t>::max() - balance) {
            throw std::overflow_error(
                "Wallet balance overflows uint64");
        }

        balance += utxo.output.value;
    }

    return balance;
}

BuildTransactionResult Wallet::build_payment(
    const Blockchain& chain,
    const Hash256& destination,
    std::uint64_t amount,
    std::uint64_t fee,
    std::uint32_t lock_time) const {

    BuildTransactionResult result;

    if (amount == 0) {
        result.error = WalletError::kInvalidAmount;
        return result;
    }

    if (amount >
        std::numeric_limits<std::uint64_t>::max() - fee) {
        result.error = WalletError::kInvalidAmount;
        return result;
    }

    const std::uint64_t required = amount + fee;

    auto candidates = spendable_utxos(chain);

    if (candidates.empty()) {
        result.error = WalletError::kNoSpendableOutputs;
        return result;
    }

    // Deterministic selection: largest output first, then OutPoint order.
    std::sort(
        candidates.begin(),
        candidates.end(),
        [](const WalletUtxo& left, const WalletUtxo& right) {
            if (left.output.value != right.output.value) {
                return left.output.value > right.output.value;
            }

            if (left.outpoint.transaction_id !=
                right.outpoint.transaction_id) {
                return left.outpoint.transaction_id <
                       right.outpoint.transaction_id;
            }

            return left.outpoint.output_index <
                   right.outpoint.output_index;
        });

    Transaction transaction;
    transaction.version = 1;
    transaction.scheme_id = scheme_->id();
    transaction.lock_time = lock_time;

    std::vector<std::pair<OwnedKey, std::uint64_t>> input_owners;

    for (const auto& candidate : candidates) {
        if (result.total_input >= required) {
            break;
        }

        const auto* owner = find_owner(candidate.output.address);

        if (!owner) {
            continue;
        }

        TransactionInput input;
        input.previous_output = candidate.outpoint;
        input.public_key = owner->keys.public_key;

        transaction.inputs.push_back(input);
        input_owners.emplace_back(*owner, candidate.output.value);

        if (candidate.output.value >
            std::numeric_limits<std::uint64_t>::max() -
                result.total_input) {
            result.error = WalletError::kInvalidAmount;
            return result;
        }

        result.total_input += candidate.output.value;
    }

    if (result.total_input < required) {
        result.error = WalletError::kInsufficientFunds;
        return result;
    }

    TransactionOutput payment;
    payment.value = amount;
    payment.address = destination;
    transaction.outputs.push_back(payment);

    const std::uint64_t change =
        result.total_input - required;

    if (change > 0) {
        // Use the first selected input's owner for deterministic change.
        TransactionOutput change_output;
        change_output.value = change;
        change_output.address = input_owners.front().first.address;
        transaction.outputs.push_back(change_output);
    }

    // Sighashes exclude all signatures, so signatures can be added one input
    // at a time without changing what earlier signatures committed to.
    for (std::size_t i = 0; i < transaction.inputs.size(); ++i) {
        transaction.inputs[i].signature =
            sign_transaction_input(
                *scheme_,
                input_owners[i].first.keys.secret_key,
                parameters_,
                transaction,
                i,
                input_owners[i].second);
    }

    result.total_output = amount + change;
    result.fee = result.total_input - result.total_output;
    result.transaction = std::move(transaction);
    result.error = WalletError::kNone;

    return result;
}

} // namespace pqc