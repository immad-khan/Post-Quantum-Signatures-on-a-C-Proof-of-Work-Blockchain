#include "pqc/signature.hpp"

#include "pqc/crypto/sha256.hpp"
#include "pqc/genesis.hpp"
#include "pqc/serialization.hpp"

#include <gtest/gtest.h>

#include <cstddef>

namespace {

pqc::Transaction sample_transaction(
    const pqc::Bytes& public_key) {

    pqc::Transaction transaction;
    transaction.scheme_id = pqc::SchemeId::kSecp256k1;

    pqc::TransactionInput input;
    input.previous_output.transaction_id.fill(0x22);
    input.previous_output.output_index = 0;
    input.public_key = public_key;

    pqc::TransactionOutput output;
    output.value = 40;
    output.address.fill(0x44);

    transaction.inputs.push_back(input);
    transaction.outputs.push_back(output);

    return transaction;
}

} // namespace

TEST(AddressTest, IsSchemeSeparatedAndDeterministic) {
    const pqc::Bytes public_key{0xaa, 0xbb, 0xcc};

    const auto address = pqc::address_from_public_key(
        pqc::SchemeId::kSecp256k1,
        public_key);

    pqc::ByteWriter writer;
    writer.write_u8(1);
    writer.write_bytes(public_key);

    EXPECT_EQ(address, pqc::sha256(writer.bytes()));

    const auto other_scheme = pqc::address_from_public_key(
        pqc::SchemeId::kMlDsa44,
        public_key);

    EXPECT_NE(address, other_scheme);
}

TEST(SighashTest, DependsOnSpentOutputValueAndInputIndex) {
    const auto parameters = pqc::demo_chain_parameters();
    const auto transaction = sample_transaction({0xaa});

    const auto first = pqc::transaction_sighash(
        parameters,
        transaction,
        0,
        50);

    const auto different_value = pqc::transaction_sighash(
        parameters,
        transaction,
        0,
        51);

    EXPECT_NE(first, different_value);

    EXPECT_THROW(
        pqc::transaction_sighash(
            parameters,
            transaction,
            1,
            50),
        std::out_of_range);
}

TEST(Secp256k1Test, SignsAndVerifiesMessage) {
    const auto scheme = pqc::make_secp256k1_scheme();
    const auto keys = scheme->generate();

    EXPECT_EQ(keys.secret_key.size(), 32U);
    EXPECT_EQ(keys.public_key.size(), 33U);

    pqc::Hash256 message{};
    message.fill(0x42);

    const auto signature =
        scheme->sign(keys.secret_key, message);

    EXPECT_TRUE(scheme->verify(
        keys.public_key,
        message,
        signature));

    auto changed_message = message;
    changed_message[0] ^= 1;

    EXPECT_FALSE(scheme->verify(
        keys.public_key,
        changed_message,
        signature));

    EXPECT_FALSE(scheme->verify(
        keys.public_key,
        message,
        pqc::Bytes{0x01, 0x02}));

    const auto other_keys = scheme->generate();

    EXPECT_FALSE(scheme->verify(
        other_keys.public_key,
        message,
        signature));
}

TEST(Secp256k1Test, RejectsWrongKeySizesAndMalformedPublicKeys) {
    const auto scheme = pqc::make_secp256k1_scheme();
    const auto keys = scheme->generate();

    pqc::Hash256 message{};

    EXPECT_THROW(
        scheme->sign(pqc::Bytes{0x01}, message),
        std::invalid_argument);

    EXPECT_FALSE(scheme->verify(
        pqc::Bytes{0x02, 0x03},
        message,
        pqc::Bytes{0x30, 0x00}));
}

TEST(TransactionSigningTest, SignatureDoesNotChangeTransactionId) {
    const auto scheme = pqc::make_secp256k1_scheme();
    const auto keys = scheme->generate();
    const auto parameters = pqc::demo_chain_parameters();

    auto transaction = sample_transaction(keys.public_key);
    const auto original_id = transaction.id();

    const auto sighash = pqc::transaction_sighash(
        parameters,
        transaction,
        0,
        50);

    transaction.inputs[0].signature =
        scheme->sign(keys.secret_key, sighash);

    EXPECT_EQ(transaction.id(), original_id);

    EXPECT_TRUE(scheme->verify(
        keys.public_key,
        sighash,
        transaction.inputs[0].signature));

    // Address ownership is now derivable from the revealed public key.
    EXPECT_EQ(
        pqc::address_from_public_key(
            transaction.scheme_id,
            keys.public_key),
        pqc::address_from_public_key(
            pqc::SchemeId::kSecp256k1,
            keys.public_key));
}