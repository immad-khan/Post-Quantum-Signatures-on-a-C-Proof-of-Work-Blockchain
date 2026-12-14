#include "pqc/genesis.hpp"

#include "pqc/pow.hpp"

#include <gtest/gtest.h>

TEST(CoinbaseTransactionTest, HasExpectedStructure) {
    const auto destination = pqc::genesis_destination();

    const auto coinbase = pqc::make_coinbase_transaction(
        5'000'000'000ULL,
        destination);

    ASSERT_EQ(coinbase.inputs.size(), 1U);
    ASSERT_EQ(coinbase.outputs.size(), 1U);

    EXPECT_TRUE(pqc::is_coinbase_transaction(coinbase));
    EXPECT_EQ(
        coinbase.inputs[0].previous_output.transaction_id,
        pqc::Hash256{});
    EXPECT_EQ(
        coinbase.inputs[0].previous_output.output_index,
        pqc::kCoinbaseOutputIndex);
    EXPECT_EQ(
        coinbase.inputs[0].public_key,
        pqc::coinbase_height_commitment(0));
    EXPECT_TRUE(coinbase.inputs[0].signature.empty());

    EXPECT_EQ(coinbase.outputs[0].value, 5'000'000'000ULL);
    EXPECT_EQ(coinbase.outputs[0].address, destination);
    EXPECT_NE(destination, pqc::Hash256{});

    const auto height_seven = pqc::make_coinbase_transaction(
        5'000'000'000ULL,
        destination,
        7);

    EXPECT_EQ(
        height_seven.inputs[0].public_key,
        pqc::coinbase_height_commitment(7));
    EXPECT_NE(height_seven.id(), coinbase.id());

    auto ordinary = coinbase;
    ordinary.inputs[0].previous_output.output_index = 0;

    EXPECT_FALSE(pqc::is_coinbase_transaction(ordinary));
}

TEST(GenesisBlockTest, IsDeterministic) {
    const auto parameters = pqc::demo_chain_parameters();

    const auto first = pqc::create_genesis_block(parameters);
    const auto second = pqc::create_genesis_block(parameters);

    EXPECT_EQ(first, second);
    EXPECT_EQ(first.hash(), second.hash());
    EXPECT_EQ(first.header.nonce, second.header.nonce);
    EXPECT_EQ(first.serialize(), second.serialize());
}

TEST(GenesisBlockTest, UsesExpectedHeaderFields) {
    const auto parameters = pqc::demo_chain_parameters();
    const auto genesis = pqc::create_genesis_block(parameters);

    EXPECT_EQ(genesis.header.version, 1U);
    EXPECT_EQ(genesis.header.previous_hash, pqc::Hash256{});
    EXPECT_EQ(
        genesis.header.timestamp,
        pqc::kGenesisTimestamp);
    EXPECT_EQ(
        genesis.header.difficulty_bits,
        parameters.initial_difficulty_bits);
}

TEST(GenesisBlockTest, ContainsExpectedCoinbaseAndMerkleRoot) {
    const auto parameters = pqc::demo_chain_parameters();
    const auto genesis = pqc::create_genesis_block(parameters);

    ASSERT_EQ(genesis.transactions.size(), 1U);

    const auto& coinbase = genesis.transactions.front();

    EXPECT_TRUE(pqc::is_coinbase_transaction(coinbase));
    ASSERT_EQ(coinbase.outputs.size(), 1U);
    EXPECT_EQ(
        coinbase.outputs[0].value,
        parameters.initial_block_subsidy);
    EXPECT_EQ(
        coinbase.outputs[0].address,
        pqc::genesis_destination());

    // With one leaf, the Merkle root equals that transaction ID.
    EXPECT_EQ(genesis.header.merkle_root, coinbase.id());
    EXPECT_TRUE(genesis.has_valid_merkle_root());
}

TEST(GenesisBlockTest, HasValidProofOfWork) {
    const auto genesis = pqc::create_genesis_block(
        pqc::demo_chain_parameters());

    EXPECT_TRUE(pqc::has_valid_proof_of_work(genesis.header));
}

TEST(GenesisBlockTest, RoundTripsAndDetectsTampering) {
    const auto genesis = pqc::create_genesis_block(
        pqc::demo_chain_parameters());

    const auto encoded = genesis.serialize();
    const auto decoded = pqc::Block::deserialize(encoded);

    EXPECT_EQ(decoded, genesis);
    EXPECT_EQ(decoded.hash(), genesis.hash());
    EXPECT_EQ(decoded.serialize(), encoded);

    auto tampered = genesis;
    ++tampered.transactions[0].outputs[0].value;

    EXPECT_FALSE(tampered.has_valid_merkle_root());

    // The unchanged header still has PoW; the transaction commitment fails.
    EXPECT_TRUE(pqc::has_valid_proof_of_work(tampered.header));
}
