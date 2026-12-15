#include "pqc/transaction_auth.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>

namespace {

pqc::Transaction make_transaction(
    const pqc::Bytes& public_key) {

    pqc::Transaction transaction;
    transaction.scheme_id = pqc::SchemeId::kSecp256k1;

    pqc::TransactionInput input;
    input.previous_output.transaction_id.fill(0x22);
    input.previous_output.output_index = 0;
    input.public_key = public_key;

    pqc::TransactionOutput payment;
    payment.value = 40;
    payment.address.fill(0x44);

    transaction.inputs.push_back(input);
    transaction.outputs.push_back(payment);

    return transaction;
}

pqc::TransactionOutput make_spent_output(
    const pqc::Bytes& public_key,
    std::uint64_t value = 50) {

    pqc::TransactionOutput output;
    output.value = value;
    output.address = pqc::address_from_public_key(
        pqc::SchemeId::kSecp256k1,
        public_key);

    return output;
}

void sign_input(
    pqc::Transaction& transaction,
    const pqc::SignatureScheme& scheme,
    const pqc::KeyPair& keys,
    const pqc::ChainParameters& parameters,
    std::uint64_t spent_value = 50) {

    transaction.inputs[0].signature =
        pqc::sign_transaction_input(
            scheme,
            keys.secret_key,
            parameters,
            transaction,
            0,
            spent_value);
}

} // namespace

TEST(TransactionAuthorizationTest, AcceptsCorrectlySignedInput) {
    const auto parameters = pqc::demo_chain_parameters();
    const auto scheme = pqc::make_secp256k1_scheme();
    const auto keys = scheme->generate();

    auto transaction = make_transaction(keys.public_key);
    const auto spent_output =
        make_spent_output(keys.public_key);

    sign_input(transaction, *scheme, keys, parameters);

    EXPECT_EQ(
        pqc::verify_transaction_input_authorization(
            parameters,
            transaction,
            0,
            spent_output),
        pqc::AuthorizationError::kNone);
}

TEST(TransactionAuthorizationTest, RejectsPublicKeyAddressMismatch) {
    const auto parameters = pqc::demo_chain_parameters();
    const auto scheme = pqc::make_secp256k1_scheme();
    const auto keys = scheme->generate();

    auto transaction = make_transaction(keys.public_key);
    auto spent_output = make_spent_output(keys.public_key);

    sign_input(transaction, *scheme, keys, parameters);

    spent_output.address.fill(0x99);

    EXPECT_EQ(
        pqc::verify_transaction_input_authorization(
            parameters,
            transaction,
            0,
            spent_output),
        pqc::AuthorizationError::kAddressMismatch);
}

TEST(TransactionAuthorizationTest, RejectsForgeryAndPostSigningMutation) {
    const auto parameters = pqc::demo_chain_parameters();
    const auto scheme = pqc::make_secp256k1_scheme();
    const auto keys = scheme->generate();
    const auto attacker_keys = scheme->generate();

    auto transaction = make_transaction(keys.public_key);
    const auto spent_output =
        make_spent_output(keys.public_key);

    const auto sighash = pqc::transaction_sighash(
        parameters,
        transaction,
        0,
        spent_output.value);

    // A valid signature from the wrong private key is still a forgery here.
    transaction.inputs[0].signature =
        scheme->sign(attacker_keys.secret_key, sighash);

    EXPECT_EQ(
        pqc::verify_transaction_input_authorization(
            parameters,
            transaction,
            0,
            spent_output),
        pqc::AuthorizationError::kInvalidSignature);

    sign_input(transaction, *scheme, keys, parameters);

    // Changing an output invalidates the previously valid signature.
    ++transaction.outputs[0].value;

    EXPECT_EQ(
        pqc::verify_transaction_input_authorization(
            parameters,
            transaction,
            0,
            spent_output),
        pqc::AuthorizationError::kInvalidSignature);
}

TEST(TransactionAuthorizationTest, BindsSpentValueAndChainId) {
    const auto parameters = pqc::demo_chain_parameters();
    const auto scheme = pqc::make_secp256k1_scheme();
    const auto keys = scheme->generate();

    auto transaction = make_transaction(keys.public_key);
    auto spent_output = make_spent_output(keys.public_key);

    sign_input(transaction, *scheme, keys, parameters);

    ++spent_output.value;

    EXPECT_EQ(
        pqc::verify_transaction_input_authorization(
            parameters,
            transaction,
            0,
            spent_output),
        pqc::AuthorizationError::kInvalidSignature);

    spent_output = make_spent_output(keys.public_key);

    auto other_chain = parameters;
    other_chain.chain_id[0] ^= 0x01U;

    EXPECT_EQ(
        pqc::verify_transaction_input_authorization(
            other_chain,
            transaction,
            0,
            spent_output),
        pqc::AuthorizationError::kInvalidSignature);
}

TEST(TransactionAuthorizationTest, RejectsUnknownAndUnsupportedSchemes) {
    const auto parameters = pqc::demo_chain_parameters();
    const auto scheme = pqc::make_secp256k1_scheme();
    const auto keys = scheme->generate();

    auto transaction = make_transaction(keys.public_key);
    const auto spent_output =
        make_spent_output(keys.public_key);

    sign_input(transaction, *scheme, keys, parameters);

    transaction.scheme_id =
        static_cast<pqc::SchemeId>(99);

    EXPECT_EQ(
        pqc::verify_transaction_input_authorization(
            parameters,
            transaction,
            0,
            spent_output),
        pqc::AuthorizationError::kUnknownScheme);

    transaction.scheme_id = pqc::SchemeId::kMlDsa44;

    EXPECT_EQ(
        pqc::verify_transaction_input_authorization(
            parameters,
            transaction,
            0,
            spent_output),
        pqc::AuthorizationError::kUnsupportedScheme);
}

TEST(TransactionAuthorizationTest, RejectsInvalidInputAndSigningScheme) {
    const auto parameters = pqc::demo_chain_parameters();
    const auto scheme = pqc::make_secp256k1_scheme();
    const auto keys = scheme->generate();

    auto transaction = make_transaction(keys.public_key);
    const auto spent_output =
        make_spent_output(keys.public_key);

    EXPECT_EQ(
        pqc::verify_transaction_input_authorization(
            parameters,
            transaction,
            1,
            spent_output),
        pqc::AuthorizationError::kInputOutOfRange);

    transaction.scheme_id = pqc::SchemeId::kMlDsa44;

    EXPECT_THROW(
        pqc::sign_transaction_input(
            *scheme,
            keys.secret_key,
            parameters,
            transaction,
            0,
            spent_output.value),
        std::invalid_argument);
}