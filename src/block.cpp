#include "pqc/block.hpp"

#include "pqc/merkle.hpp"
#include "pqc/serialization.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace pqc {

Bytes Block::serialize() const {
    if (transactions.size() >
        std::numeric_limits<std::uint32_t>::max()) {
        throw std::length_error(
            "Transaction count exceeds the uint32 encoding limit");
    }

    ByteWriter writer;

    const auto encoded_header = header.serialize();
    writer.write_bytes(encoded_header);

    writer.write_u32_le(
        static_cast<std::uint32_t>(transactions.size()));

    for (const auto& transaction : transactions) {
        const auto encoded_transaction = transaction.serialize();
        writer.write_bytes(encoded_transaction);
    }

    return writer.bytes();
}

Block Block::deserialize(std::span<const Byte> input) {
    ByteReader reader{input};
    Block block;

    const auto encoded_header =
        reader.read_bytes(BlockHeader::kSerializedSize);

    block.header = BlockHeader::deserialize(encoded_header);

    const auto transaction_count = reader.read_u32_le();

    // An empty transaction currently requires 17 bytes:
    // version, scheme, input count, output count, and lock time.
    constexpr std::size_t kMinimumTransactionSize = 17;

    if (transaction_count >
        reader.remaining() / kMinimumTransactionSize) {
        throw std::out_of_range(
            "Transaction count is impossible for the remaining block size");
    }

    block.transactions.reserve(transaction_count);

    for (std::uint32_t i = 0; i < transaction_count; ++i) {
        block.transactions.push_back(
            Transaction::decode(reader));
    }

    reader.require_empty();

    return block;
}

Hash256 Block::hash() const {
    return header.hash();
}

std::vector<Hash256> Block::transaction_ids() const {
    std::vector<Hash256> ids;
    ids.reserve(transactions.size());

    for (const auto& transaction : transactions) {
        ids.push_back(transaction.id());
    }

    return ids;
}

Hash256 Block::computed_merkle_root() const {
    const auto ids = transaction_ids();
    return pqc::calculate_merkle_root(ids);
}

bool Block::has_valid_merkle_root() const {
    return header.merkle_root == computed_merkle_root();
}

} // namespace pqc