#pragma once

#include "pqc/chain_params.hpp"
#include "pqc/signature.hpp"
#include "pqc/transaction.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace pqc {

enum class AuthorizationError {
    kNone,
    kInputOutOfRange,
    kUnknownScheme,
    kUnsupportedScheme,
    kAddressMismatch,
    kInvalidSignature
};

[[nodiscard]] const char* authorization_error_message(
    AuthorizationError error) noexcept;

// Verifies one regular transaction input against the output it spends.
// Coinbase inputs must not be passed to this function.
[[nodiscard]] AuthorizationError verify_transaction_input_authorization(
    const ChainParameters& parameters,
    const Transaction& transaction,
    std::size_t input_index,
    const TransactionOutput& spent_output);

// Produces a signature for one input. The caller assigns the returned bytes
// to transaction.inputs[input_index].signature.
[[nodiscard]] Bytes sign_transaction_input(
    const SignatureScheme& scheme,
    std::span<const Byte> secret_key,
    const ChainParameters& parameters,
    const Transaction& transaction,
    std::size_t input_index,
    std::uint64_t spent_output_value);

} // namespace pqc