#include "pqc/block.hpp"

#include "pqc/merkle.hpp"
#include "pqc/serialization.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace {

pqc::Transaction make_transaction(std::uint32_t salt) {
    pqc::Transaction transaction;

    transaction.version = 1;
    transaction.scheme_id = pqc::SchemeId::kSecp256k1;
    transaction.lock_time = salt;

    pqc::TransactionInput input;
    input.previous_output.transaction_id.fill(0x33);
    input.previous_output.output_index = salt;
    input.public_key = {0xaa, 0xbb};
    input.signature = {0xcc, 0xdd, 0xee};

    pqc::TransactionOutput output;
    output.value = 100 + salt;
    output.address.fill(static_cast<pqc::Byte>(salt));

    transaction.inputs.push_back(input);
    transaction.outputs.push_back(output);

    return transaction;
}

pqc::Block make_block() {
    pqc::Block block;

    block.header.version = 1;
    block.header.previous_hash.fill(0x11);
    block.header.timestamp = 1'700'000'000;
    block.header.difficulty_bits = 0x2000ffffU;
    block.header.nonce = 7;

    block.transactions.push_back(make_transaction(1));
    block.transactions.push_back(make_transaction(2));

    block.header.merkle_root = block.computed_merkle_root();

    return block;
}

} // namespace

TEST(BlockTest, EmptyBlockCanBeStructurallyDecoded) {
    const pqc::Block original;
    const auto encoded = original.serialize();

    // 88-byte header plus a zero transaction count.
    ASSERT_EQ(encoded.size(), 92U);

    const auto decoded = pqc::Block::deserialize(encoded);

    EXPECT_EQ(decoded, original);
    EXPECT_TRUE(decoded.transactions.empty());
    EXPECT_EQ(decoded.computed_merkle_root(), pqc::Hash256{});
}

TEST(BlockTest, PopulatedBlockRoundTrips) {
    const auto original = make_block();
    const auto encoded = original.serialize();

    const auto decoded = pqc::Block::deserialize(encoded);

    EXPECT_EQ(decoded, original);
    EXPECT_EQ(decoded.serialize(), encoded);
    EXPECT_EQ(decoded.hash(), original.hash());
    EXPECT_TRUE(decoded.has_valid_merkle_root());
}

TEST(BlockTest, ComputesMerkleRootFromOrderedTransactionIds) {
    const auto block = make_block();
    const auto ids = block.transaction_ids();

    ASSERT_EQ(ids.size(), 2U);
    EXPECT_EQ(ids[0], block.transactions[0].id());
    EXPECT_EQ(ids[1], block.transactions[1].id());

    EXPECT_EQ(
        block.computed_merkle_root(),
        pqc::calculate_merkle_root(ids));

    EXPECT_TRUE(block.has_valid_merkle_root());
}

TEST(BlockTest, DetectsTransactionMutation) {
    auto block = make_block();

    ++block.transactions[0].outputs[0].value;

    EXPECT_FALSE(block.has_valid_merkle_root());

    block.header.merkle_root = block.computed_merkle_root();
    EXPECT_TRUE(block.has_valid_merkle_root());
}

TEST(BlockTest, TruncatedBlocksAreRejected) {
    const auto encoded = make_block().serialize();

    const std::size_t lengths[]{
        0,
        87,
        88,
        91,
        encoded.size() - 1
    };

    for (const auto length : lengths) {
        SCOPED_TRACE(length);

        const pqc::Bytes truncated(
            encoded.begin(),
            encoded.begin() + length);

        EXPECT_THROW(
            pqc::Block::deserialize(truncated),
            std::out_of_range);
    }
}

TEST(BlockTest, TrailingBytesAreRejected) {
    auto encoded = make_block().serialize();
    encoded.push_back(0x00);

    EXPECT_THROW(
        pqc::Block::deserialize(encoded),
        std::invalid_argument);
}

TEST(BlockTest, ImpossibleTransactionCountIsRejected) {
    const auto block = make_block();
    const auto encoded_header = block.header.serialize();

    pqc::ByteWriter writer;
    writer.write_bytes(encoded_header);

    // Claims one transaction but supplies no transaction bytes.
    writer.write_u32_le(1);

    EXPECT_THROW(
        pqc::Block::deserialize(writer.bytes()),
        std::out_of_range);
}