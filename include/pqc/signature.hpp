#pragma once

#include "pqc/chain_params.hpp"
#include "pqc/transaction.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace pqc {

using SignatureBytes = Bytes;

struct KeyPair {
    Bytes public_key;
    Bytes secret_key;
};

// Raw 32-byte digest signed by a transaction input.
Hash256 transaction_sighash(
    const ChainParameters& parameters,
    const Transaction& transaction,
    std::size_t input_index,
    std::uint64_t spent_output_value);

// address = SHA-256(scheme_id_byte || raw public key).
Hash256 address_from_public_key(
    SchemeId scheme,
    std::span<const Byte> public_key);

// True when the byte value names a currently defined scheme.
bool is_known_scheme(SchemeId scheme) noexcept;

class SignatureScheme {
public:
    virtual ~SignatureScheme() = default;

    virtual SchemeId id() const noexcept = 0;

    virtual KeyPair generate() const = 0;

    // The message must be exactly 32 bytes.
    virtual Bytes sign(
        std::span<const Byte> secret_key,
        const Hash256& message) const = 0;

    // Verification returns false for malformed keys or signatures rather
    // than throwing, so untrusted transaction data is safe to validate.
    virtual bool verify(
        std::span<const Byte> public_key,
        const Hash256& message,
        std::span<const Byte> signature) const noexcept = 0;
};

// Creates a fresh secp256k1 implementation.
std::unique_ptr<SignatureScheme> make_secp256k1_scheme();

// Returns a scheme implementation, or nullptr for an unknown/unsupported ID.
std::unique_ptr<SignatureScheme> make_signature_scheme(
    SchemeId scheme);

} // namespace pqc