#include "pqc/block_header.hpp"

#include "pqc/crypto/sha256.hpp"
#include "pqc/serialization.hpp"

#include <algorithm>
#include <stdexcept>

namespace pqc {

Bytes BlockHeader::serialize() const {
    ByteWriter writer;

    writer.write_u32_le(version);
    writer.write_bytes(previous_hash);
    writer.write_bytes(merkle_root);
    writer.write_u64_le(timestamp);
    writer.write_u32_le(difficulty_bits);
    writer.write_u64_le(nonce);

    Bytes encoded = writer.bytes();

    if (encoded.size() != kSerializedSize) {
        throw std::logic_error(
            "BlockHeader serialization produced an unexpected size");
    }

    return encoded;
}

BlockHeader BlockHeader::deserialize(std::span<const Byte> input) {
    ByteReader reader{input};
    BlockHeader header;

    header.version = reader.read_u32_le();

    const auto previous =
        reader.read_bytes(header.previous_hash.size());

    std::copy(
        previous.begin(),
        previous.end(),
        header.previous_hash.begin());

    const auto merkle =
        reader.read_bytes(header.merkle_root.size());

    std::copy(
        merkle.begin(),
        merkle.end(),
        header.merkle_root.begin());

    header.timestamp = reader.read_u64_le();
    header.difficulty_bits = reader.read_u32_le();
    header.nonce = reader.read_u64_le();

    reader.require_empty();

    return header;
}

Hash256 BlockHeader::hash() const {
    const Bytes encoded = serialize();
    return sha256d(encoded);
}

} // namespace pqc