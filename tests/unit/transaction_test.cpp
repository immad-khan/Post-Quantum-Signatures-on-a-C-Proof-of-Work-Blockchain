#include "pqc/transaction.hpp"

#include "pqc/crypto/sha256.hpp"
#include "pqc/serialization.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <stdexcept>
#include <string>

namespace {

pqc::Transaction make_transaction() {
    pqc::Transaction transaction;

    transaction.version = 1;
    transaction.scheme_id = pqc::SchemeId::kSecp256k1;
    transaction.lock_time = 9;

    pqc::TransactionInput input;
    input.previous_output.transaction_id.fill(0x00);
    input.previous_output.output_index = 2;
    input.public_key = {0xaa, 0xbb};
    input.signature = {0xcc, 0xdd, 0xee};

    pqc::TransactionOutput output;
    output.value = 42;
    output.address.fill(0x11);

    transaction.inputs.push_back(input);
    transaction.outputs.push_back(output);

    return transaction;
}

} // namespace

TEST(TransactionTest, FullAndTxIdEncodingsAreExact) {
    const auto transaction = make_transaction();
    const auto full = transaction.serialize();

    std::string expected =
        "01000000"       // Version
        "01"             // secp256k1
        "01000000";      // One input

    expected += std::string(64, '0'); // Previous transaction ID

    expected +=
        "02000000"       // Previous output index
        "02000000"       // Public-key length
        "aabb"           // Public key
        "03000000"       // Signature length
        "ccddee"         // Signature
        "01000000"       // One output
        "2a00000000000000"; // Value: 42

    for (int i = 0; i < 32; ++i) {
        expected += "11";
    }

    expected += "09000000"; // Lock time

    EXPECT_EQ(pqc::to_hex(full), expected);

    const std::string signature_encoding = "03000000ccddee";
    const auto signature_position =
        expected.find(signature_encoding);

    ASSERT_NE(signature_position, std::string::npos);

    std::string expected_txid_encoding = expected;
    expected_txid_encoding.erase(
        signature_position,
        signature_encoding.size());

    EXPECT_EQ(
        pqc::to_hex(transaction.serialize_for_txid()),
        expected_txid_encoding);
}

TEST(TransactionTest, PopulatedTransactionRoundTrips) {
    const auto original = make_transaction();
    const auto encoded = original.serialize();

    const auto decoded = pqc::Transaction::deserialize(encoded);

    EXPECT_EQ(decoded, original);
    EXPECT_EQ(decoded.serialize(), encoded);
    EXPECT_EQ(decoded.id(), original.id());
}

TEST(TransactionTest, EmptyTransactionCanBeStructurallyDecoded) {
    const pqc::Transaction original;
    const auto encoded = original.serialize();

    const auto decoded = pqc::Transaction::deserialize(encoded);

    EXPECT_EQ(decoded, original);
    EXPECT_TRUE(decoded.inputs.empty());
    EXPECT_TRUE(decoded.outputs.empty());
}

TEST(TransactionTest, EveryTruncatedEncodingIsRejected) {
    const auto encoded = make_transaction().serialize();

    for (std::size_t length = 0;
         length < encoded.size();
         ++length) {
        SCOPED_TRACE(length);

        const pqc::Bytes truncated(
            encoded.begin(),
            encoded.begin() + length);

        EXPECT_THROW(
            pqc::Transaction::deserialize(truncated),
            std::out_of_range);
    }
}

TEST(TransactionTest, TrailingBytesAreRejected) {
    auto encoded = make_transaction().serialize();
    encoded.push_back(0x00);

    EXPECT_THROW(
        pqc::Transaction::deserialize(encoded),
        std::invalid_argument);
}

TEST(TransactionTest, ImpossibleInputCountIsRejected) {
    pqc::ByteWriter writer;

    writer.write_u32_le(1);
    writer.write_u8(1);
    writer.write_u32_le(0xffffffffU);

    EXPECT_THROW(
        pqc::Transaction::deserialize(writer.bytes()),
        std::out_of_range);
}

TEST(TransactionTest, SignatureDoesNotChangeTransactionId) {
    const auto original = make_transaction();
    auto changed = original;

    changed.inputs[0].signature = {0x01, 0x02, 0x03, 0x04};

    EXPECT_EQ(changed.id(), original.id());
    EXPECT_NE(changed.serialize(), original.serialize());
}

TEST(TransactionTest, OtherFieldsChangeTransactionId) {
    const auto original = make_transaction();
    const auto original_id = original.id();

    EXPECT_EQ(original_id, pqc::sha256d(
        original.serialize_for_txid()));

    auto changed = original;
    ++changed.version;
    EXPECT_NE(changed.id(), original_id);

    changed = original;
    changed.inputs[0].public_key[0] ^= 0x01U;
    EXPECT_NE(changed.id(), original_id);

    changed = original;
    ++changed.inputs[0].previous_output.output_index;
    EXPECT_NE(changed.id(), original_id);

    changed = original;
    ++changed.outputs[0].value;
    EXPECT_NE(changed.id(), original_id);

    changed = original;
    changed.outputs[0].address[0] ^= 0x01U;
    EXPECT_NE(changed.id(), original_id);

    changed = original;
    ++changed.lock_time;
    EXPECT_NE(changed.id(), original_id);
}