#include "pqc/signature.hpp"

#include "pqc/crypto/sha256.hpp"
#include "pqc/serialization.hpp"

#include <array>
#include <stdexcept>

namespace pqc {

Hash256 transaction_sighash(
    const ChainParameters& parameters,
    const Transaction& transaction,
    std::size_t input_index,
    std::uint64_t spent_output_value) {

    if (input_index >= transaction.inputs.size()) {
        throw std::out_of_range(
            "Cannot sighash a missing transaction input");
    }

    ByteWriter writer;

    writer.write_bytes(parameters.chain_id);
    writer.write_u8(static_cast<Byte>(transaction.scheme_id));

    const auto encoded =
        transaction.serialize_for_txid();

    writer.write_bytes(encoded);

    writer.write_u32_le(
        static_cast<std::uint32_t>(input_index));
    writer.write_u64_le(spent_output_value);

    // Single SHA-256 over the complete signing message.
    return sha256(writer.bytes());
}

Hash256 address_from_public_key(
    SchemeId scheme,
    std::span<const Byte> public_key) {

    ByteWriter writer;

    writer.write_u8(static_cast<Byte>(scheme));
    writer.write_bytes(public_key);

    return sha256(writer.bytes());
}

bool is_known_scheme(SchemeId scheme) noexcept {
    switch (scheme) {
        case SchemeId::kSecp256k1:
        case SchemeId::kMlDsa44:
        case SchemeId::kFalcon512:
        case SchemeId::kSlhDsaSha2128s:
        case SchemeId::kHybridSecp256k1MlDsa44:
            return true;
    }

    return false;
}

} // namespace pqc