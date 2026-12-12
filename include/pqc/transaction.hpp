#pragma once

#include "pqc/types.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace pqc {

enum class SchemeId : Byte {
    kSecp256k1 = 1,
    kMlDsa44 = 2,
    kFalcon512 = 3,
    kSlhDsaSha2128s = 4,
    kHybridSecp256k1MlDsa44 = 5
};

struct OutPoint {
    Hash256 transaction_id{};
    std::uint32_t output_index = 0;

    bool operator==(const OutPoint&) const = default;
};

struct TransactionInput {
    OutPoint previous_output{};
    Bytes public_key;
    Bytes signature;

    bool operator==(const TransactionInput&) const = default;
};

struct TransactionOutput {
    std::uint64_t value = 0;
    Hash256 address{};

    bool operator==(const TransactionOutput&) const = default;
};

class ByteReader;

struct Transaction {
    std::uint32_t version = 1;
    SchemeId scheme_id = SchemeId::kSecp256k1;
    std::vector<TransactionInput> inputs;
    std::vector<TransactionOutput> outputs;
    std::uint32_t lock_time = 0;

    // Full encoding, including public keys and signatures.
    [[nodiscard]] Bytes serialize() const;

    // Canonical transaction-ID encoding.
    // Signature lengths and signature bytes are omitted.
    [[nodiscard]] Bytes serialize_for_txid() const;

    // Reads one transaction from a larger message and advances the reader.
    // Used by composite formats such as Block.
    [[nodiscard]] static Transaction decode(ByteReader& reader);

    // Decodes exactly one full transaction.
    // This performs structural decoding, not semantic validation.
    [[nodiscard]] static Transaction deserialize(
        std::span<const Byte> input);

    // SHA256d of serialize_for_txid().
    [[nodiscard]] Hash256 id() const;

    bool operator==(const Transaction&) const = default;
};

} // namespace pqc
