#include "pqc/transaction_auth.hpp"

#include <stdexcept>

namespace pqc {

const char* authorization_error_message(
    AuthorizationError error) noexcept {

    switch (error) {
        case AuthorizationError::kNone:
            return "no error";
        case AuthorizationError::kInputOutOfRange:
            return "transaction input index is out of range";
        case AuthorizationError::kUnknownScheme:
            return "transaction uses an unknown signature scheme";
        case AuthorizationError::kUnsupportedScheme:
            return "transaction signature scheme is not implemented";
        case AuthorizationError::kAddressMismatch:
            return "public key does not match the spent output address";
        case AuthorizationError::kInvalidSignature:
            return "transaction input signature is invalid";
    }

    return "unknown authorization error";
}

AuthorizationError verify_transaction_input_authorization(
    const ChainParameters& parameters,
    const Transaction& transaction,
    std::size_t input_index,
    const TransactionOutput& spent_output) {

    if (input_index >= transaction.inputs.size()) {
        return AuthorizationError::kInputOutOfRange;
    }

    if (!is_known_scheme(transaction.scheme_id)) {
        return AuthorizationError::kUnknownScheme;
    }

    const auto verifier =
        make_signature_scheme(transaction.scheme_id);

    if (!verifier) {
        return AuthorizationError::kUnsupportedScheme;
    }

    const auto& input = transaction.inputs[input_index];

    const auto derived_address = address_from_public_key(
        transaction.scheme_id,
        input.public_key);

    if (derived_address != spent_output.address) {
        return AuthorizationError::kAddressMismatch;
    }

    const auto sighash = transaction_sighash(
        parameters,
        transaction,
        input_index,
        spent_output.value);

    if (!verifier->verify(
            input.public_key,
            sighash,
            input.signature)) {
        return AuthorizationError::kInvalidSignature;
    }

    return AuthorizationError::kNone;
}

Bytes sign_transaction_input(
    const SignatureScheme& scheme,
    std::span<const Byte> secret_key,
    const ChainParameters& parameters,
    const Transaction& transaction,
    std::size_t input_index,
    std::uint64_t spent_output_value) {

    if (scheme.id() != transaction.scheme_id) {
        throw std::invalid_argument(
            "Signature scheme does not match the transaction scheme");
    }

    const auto sighash = transaction_sighash(
        parameters,
        transaction,
        input_index,
        spent_output_value);

    return scheme.sign(secret_key, sighash);
}

} // namespace pqc