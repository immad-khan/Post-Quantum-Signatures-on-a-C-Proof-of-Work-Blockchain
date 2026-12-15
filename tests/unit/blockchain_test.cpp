#include "pqc/blockchain.hpp"

#include "pqc/genesis.hpp"
#include "pqc/pow.hpp"
#include "pqc/signature.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>
#include <utility>

namespace {

constexpr std::uint64_t kMiningAttempts = 1'000'000;

void remine(pqc::Block& block) {
    block.header.merkle_root = block.computed_merkle_root();
    block.header.nonce = 0;

    const auto mined = pqc::mine_block_header(
        block.header,
        kMiningAttempts);

    if (!mined) {
        throw std::runtime_error("Test block mining failed");
    }

    block.header = *mined;
}

pqc::Block make_child(
    const pqc::Block& parent,
    const pqc::ChainParameters& parameters,
    std::uint64_t height = 1) {

    pqc::Block child;

    child.header.version = 1;
    child.header.previous_hash = parent.hash();
    child.header.timestamp =
        parent.header.timestamp +
        parameters.target_block_time_seconds;
    child.header.difficulty_bits =
        parent.header.difficulty_bits;

    child.transactions.push_back(
        pqc::make_coinbase_transaction(
            parameters.initial_block_subsidy,
            pqc::genesis_destination(),
            height));

    remine(child);
    return child;
}

const pqc::SignatureScheme& blockchain_test_scheme() {
    static const auto scheme = pqc::make_secp256k1_scheme();
    return *scheme;
}

const pqc::KeyPair& blockchain_test_keys() {
    static const auto keys = blockchain_test_scheme().generate();
    return keys;
}

pqc::Hash256 blockchain_test_address() {
    return pqc::address_from_public_key(
        pqc::SchemeId::kSecp256k1,
        blockchain_test_keys().public_key);
}

pqc::Transaction make_test_spend(
    const pqc::OutPoint& previous,
    std::uint64_t value,
    std::uint64_t spent_value) {

    pqc::Transaction transaction;
    transaction.scheme_id = pqc::SchemeId::kSecp256k1;
    pqc::TransactionInput input;
    input.previous_output = previous;
    input.public_key = blockchain_test_keys().public_key;

    pqc::TransactionOutput output;
    output.value = value;
    output.address.fill(0x77);

    transaction.inputs.push_back(input);
    transaction.outputs.push_back(output);
    transaction.inputs[0].signature = pqc::sign_transaction_input(
        blockchain_test_scheme(), blockchain_test_keys().secret_key,
        pqc::demo_chain_parameters(), transaction, 0, spent_value);
    return transaction;
}

pqc::OutPoint coinbase_outpoint(const pqc::Block& block) {
    return pqc::OutPoint{block.transactions.front().id(), 0};
}

} // namespace

TEST(BlockchainTest, InitializesWithGenesisAtHeightZero) {
    pqc::Blockchain chain;

    EXPECT_EQ(chain.height(), 0U);
    EXPECT_EQ(
        chain.tip(),
        pqc::create_genesis_block(chain.parameters()));
    EXPECT_EQ(chain.block_at(0), chain.tip());
    EXPECT_THROW(chain.block_at(1), std::out_of_range);
}

TEST(BlockchainTest, ConnectsSequentialValidBlocks) {
    pqc::Blockchain chain;

    const auto first = make_child(
        chain.tip(), chain.parameters());

    EXPECT_EQ(
        chain.connect_block(first),
        pqc::BlockError::kNone);

    const auto second = make_child(
        chain.tip(), chain.parameters(), 2);

    EXPECT_EQ(
        chain.connect_block(second),
        pqc::BlockError::kNone);

    EXPECT_EQ(chain.height(), 2U);
    EXPECT_EQ(chain.block_at(1), first);
    EXPECT_EQ(chain.block_at(2), second);
    EXPECT_EQ(chain.tip(), second);
    EXPECT_EQ(
        second.header.previous_hash,
        first.hash());
}

TEST(BlockchainTest, RejectsEmptyBlock) {
    pqc::Blockchain chain;
    const pqc::Block empty;

    EXPECT_EQ(
        chain.connect_block(empty),
        pqc::BlockError::kEmptyBlock);
    EXPECT_EQ(chain.height(), 0U);
}

TEST(BlockchainTest, RejectsMissingAndAdditionalCoinbase) {
    pqc::Blockchain chain;

    auto missing = make_child(
        chain.tip(), chain.parameters());

    missing.transactions.front() = pqc::Transaction{};

    EXPECT_EQ(
        chain.connect_block(missing),
        pqc::BlockError::kMissingCoinbase);

    auto additional = make_child(
        chain.tip(), chain.parameters());

    additional.transactions.push_back(
        pqc::make_coinbase_transaction(
            1,
            pqc::genesis_destination()));

    remine(additional);

    EXPECT_EQ(
        chain.connect_block(additional),
        pqc::BlockError::kAdditionalCoinbase);

    EXPECT_EQ(chain.height(), 0U);
}

TEST(BlockchainTest, RejectsInvalidMerkleRootWithoutChangingChain) {
    pqc::Blockchain chain;

    auto invalid = make_child(
        chain.tip(), chain.parameters());

    // The header and its valid PoW stay unchanged, but its transaction
    // commitment no longer matches the modified transaction.
    ++invalid.transactions[0].outputs[0].value;

    const auto old_tip = chain.tip();

    EXPECT_EQ(
        chain.connect_block(invalid),
        pqc::BlockError::kInvalidMerkleRoot);

    EXPECT_EQ(chain.height(), 0U);
    EXPECT_EQ(chain.tip(), old_tip);
}

TEST(BlockchainTest, RejectsInvalidProofOfWork) {
    pqc::Blockchain chain;

    auto invalid = make_child(
        chain.tip(), chain.parameters());

    // Deterministically move away from any valid nonce we encounter.
    for (std::uint32_t i = 0;
         i < 10'000 &&
         pqc::has_valid_proof_of_work(invalid.header);
         ++i) {
        ++invalid.header.nonce;
    }

    ASSERT_FALSE(pqc::has_valid_proof_of_work(invalid.header));

    EXPECT_EQ(
        chain.connect_block(invalid),
        pqc::BlockError::kInvalidProofOfWork);

    EXPECT_EQ(chain.height(), 0U);
}

TEST(BlockchainTest, RejectsBlockThatDoesNotExtendTip) {
    pqc::Blockchain chain;

    auto orphan = make_child(
        chain.tip(), chain.parameters());

    orphan.header.previous_hash[0] ^= 0x01U;
    remine(orphan);

    ASSERT_TRUE(pqc::has_valid_proof_of_work(orphan.header));

    EXPECT_EQ(
        chain.connect_block(orphan),
        pqc::BlockError::kWrongPreviousHash);

    EXPECT_EQ(chain.height(), 0U);
}

TEST(BlockchainTest, RejectsUnexpectedDifficulty) {
    pqc::Blockchain chain;

    auto invalid = make_child(
        chain.tip(), chain.parameters());

    // A different valid compact target, approximately twice as difficult.
    invalid.header.difficulty_bits = 0x20007fffU;
    remine(invalid);

    ASSERT_TRUE(pqc::has_valid_proof_of_work(invalid.header));

    EXPECT_EQ(
        chain.connect_block(invalid),
        pqc::BlockError::kUnexpectedDifficulty);

    EXPECT_EQ(chain.height(), 0U);
}

TEST(BlockchainTest, RejectsUnsupportedVersion) {
    pqc::Blockchain chain;

    auto invalid = make_child(
        chain.tip(), chain.parameters());

    invalid.header.version = 2;
    remine(invalid);

    EXPECT_EQ(
        chain.connect_block(invalid),
        pqc::BlockError::kUnsupportedVersion);

    EXPECT_EQ(chain.height(), 0U);
}

TEST(BlockchainTest, TracksUniqueCoinbaseUtxosAcrossHeights) {
    pqc::Blockchain chain;
    const auto first = make_child(chain.tip(), chain.parameters(), 1);
    ASSERT_EQ(chain.connect_block(first), pqc::BlockError::kNone);
    const auto second = make_child(chain.tip(), chain.parameters(), 2);
    ASSERT_EQ(chain.connect_block(second), pqc::BlockError::kNone);

    EXPECT_NE(chain.find_utxo(coinbase_outpoint(chain.block_at(0))), nullptr);
    EXPECT_NE(chain.find_utxo(coinbase_outpoint(first)), nullptr);
    EXPECT_NE(chain.find_utxo(coinbase_outpoint(second)), nullptr);
    EXPECT_EQ(chain.utxo_size(), 3U);
}

TEST(BlockchainTest, RejectsWrongCoinbaseHeightWithoutChangingState) {
    pqc::Blockchain chain;
    auto invalid = make_child(chain.tip(), chain.parameters(), 1);
    invalid.transactions.front() = pqc::make_coinbase_transaction(
        chain.parameters().initial_block_subsidy,
        pqc::genesis_destination(),
        99);
    remine(invalid);

    const auto old_tip = chain.tip();
    EXPECT_EQ(
        chain.connect_block(invalid),
        pqc::BlockError::kInvalidCoinbaseHeight);
    EXPECT_EQ(chain.height(), 0U);
    EXPECT_EQ(chain.tip(), old_tip);
    EXPECT_EQ(chain.utxo_size(), 1U);
}

TEST(BlockchainTest, RejectsUtxoFailureWithoutChangingChain) {
    auto parameters = pqc::demo_chain_parameters();
    parameters.coinbase_maturity = 0;
    parameters.genesis_destination_override = blockchain_test_address();
    pqc::Blockchain chain(parameters);
    const auto genesis_outpoint = coinbase_outpoint(chain.tip());
    auto invalid = make_child(chain.tip(), chain.parameters(), 1);
    invalid.transactions.push_back(make_test_spend(
        genesis_outpoint,
        parameters.initial_block_subsidy + 1,
        parameters.initial_block_subsidy));
    remine(invalid);

    const auto old_tip = chain.tip();
    EXPECT_EQ(
        chain.connect_block(invalid),
        pqc::BlockError::kUtxoValidationFailed);
    EXPECT_EQ(chain.height(), 0U);
    EXPECT_EQ(chain.tip(), old_tip);
    EXPECT_EQ(chain.utxo_size(), 1U);
    EXPECT_NE(chain.find_utxo(genesis_outpoint), nullptr);
}

TEST(BlockchainTest, DisconnectTipRestoresChainAndUtxoState) {
    auto parameters = pqc::demo_chain_parameters();
    parameters.coinbase_maturity = 0;
    parameters.genesis_destination_override = blockchain_test_address();
    pqc::Blockchain chain(parameters);
    const auto genesis = chain.tip();
    const auto genesis_outpoint = coinbase_outpoint(genesis);

    auto child = make_child(chain.tip(), chain.parameters(), 1);
    const auto payment = make_test_spend(
        genesis_outpoint,
        parameters.initial_block_subsidy - 10,
        parameters.initial_block_subsidy);
    const pqc::OutPoint payment_outpoint{payment.id(), 0};
    child.transactions.push_back(payment);
    remine(child);

    ASSERT_EQ(chain.connect_block(child), pqc::BlockError::kNone);
    EXPECT_EQ(chain.height(), 1U);
    EXPECT_EQ(chain.find_utxo(genesis_outpoint), nullptr);
    EXPECT_NE(chain.find_utxo(payment_outpoint), nullptr);
    EXPECT_EQ(chain.utxo_size(), 2U);

    EXPECT_TRUE(chain.disconnect_tip());
    EXPECT_EQ(chain.height(), 0U);
    EXPECT_EQ(chain.tip(), genesis);
    EXPECT_EQ(chain.utxo_size(), 1U);
    EXPECT_EQ(chain.find_utxo(payment_outpoint), nullptr);

    const auto* restored = chain.find_utxo(genesis_outpoint);
    ASSERT_NE(restored, nullptr);
    EXPECT_EQ(restored->output.value, parameters.initial_block_subsidy);
    EXPECT_FALSE(chain.disconnect_tip());
}

TEST(BlockchainTest, RejectsCoinbaseAboveSubsidy) {
    pqc::Blockchain chain;
    auto invalid = make_child(chain.tip(), chain.parameters(), 1);
    ++invalid.transactions.front().outputs.front().value;
    remine(invalid);

    const auto old_tip = chain.tip();
    EXPECT_EQ(
        chain.connect_block(invalid),
        pqc::BlockError::kCoinbaseExceedsAllowance);
    EXPECT_EQ(chain.height(), 0U);
    EXPECT_EQ(chain.tip(), old_tip);
    EXPECT_EQ(chain.utxo_size(), 1U);
}

TEST(BlockchainTest, AllowsCoinbaseToCollectActualFees) {
    auto parameters = pqc::demo_chain_parameters();
    parameters.coinbase_maturity = 0;
    parameters.genesis_destination_override = blockchain_test_address();
    pqc::Blockchain chain(parameters);
    const auto genesis_outpoint = coinbase_outpoint(chain.tip());
    const auto subsidy = parameters.initial_block_subsidy;

    auto child = make_child(chain.tip(), parameters, 1);
    child.transactions.push_back(
        make_test_spend(genesis_outpoint, subsidy - 100, subsidy));
    child.transactions.front().outputs.front().value = subsidy + 100;
    remine(child);

    EXPECT_EQ(chain.connect_block(child), pqc::BlockError::kNone);
    EXPECT_EQ(chain.height(), 1U);
}

TEST(BlockchainTest, RejectsCoinbaseClaimingMoreThanActualFees) {
    auto parameters = pqc::demo_chain_parameters();
    parameters.coinbase_maturity = 0;
    parameters.genesis_destination_override = blockchain_test_address();
    pqc::Blockchain chain(parameters);
    const auto genesis_outpoint = coinbase_outpoint(chain.tip());
    const auto subsidy = parameters.initial_block_subsidy;

    auto invalid = make_child(chain.tip(), parameters, 1);
    invalid.transactions.push_back(
        make_test_spend(genesis_outpoint, subsidy - 100, subsidy));
    invalid.transactions.front().outputs.front().value = subsidy + 101;
    remine(invalid);

    const auto old_tip = chain.tip();
    EXPECT_EQ(
        chain.connect_block(invalid),
        pqc::BlockError::kCoinbaseExceedsAllowance);
    EXPECT_EQ(chain.height(), 0U);
    EXPECT_EQ(chain.tip(), old_tip);
    EXPECT_EQ(chain.utxo_size(), 1U);
    ASSERT_NE(chain.find_utxo(genesis_outpoint), nullptr);
}

TEST(BlockchainTest, RejectsTimestampNotAfterMedianTimePast) {
    pqc::Blockchain chain;
    auto invalid = make_child(chain.tip(), chain.parameters(), 1);
    invalid.header.timestamp = chain.tip().header.timestamp;
    remine(invalid);

    constexpr std::uint64_t validation_time =
        pqc::kGenesisTimestamp + 1'000;

    EXPECT_EQ(
        chain.connect_block(invalid, validation_time),
        pqc::BlockError::kTimestampNotAfterMedian);
    EXPECT_EQ(chain.height(), 0U);
    EXPECT_EQ(chain.utxo_size(), 1U);
}

TEST(BlockchainTest, RejectsTimestampTooFarInFuture) {
    pqc::Blockchain chain;
    auto invalid = make_child(chain.tip(), chain.parameters(), 1);
    constexpr std::uint64_t validation_time =
        pqc::kGenesisTimestamp + 1'000;
    invalid.header.timestamp =
        validation_time +
        chain.parameters().max_future_block_time_seconds + 1;
    remine(invalid);

    EXPECT_EQ(
        chain.connect_block(invalid, validation_time),
        pqc::BlockError::kTimestampTooFarInFuture);
    EXPECT_EQ(chain.height(), 0U);
    EXPECT_EQ(chain.utxo_size(), 1U);
}

TEST(BlockchainTest, AcceptsTimestampExactlyAtFutureLimit) {
    pqc::Blockchain chain;
    auto valid = make_child(chain.tip(), chain.parameters(), 1);
    constexpr std::uint64_t validation_time =
        pqc::kGenesisTimestamp + 1'000;
    valid.header.timestamp =
        validation_time +
        chain.parameters().max_future_block_time_seconds;
    remine(valid);

    EXPECT_EQ(
        chain.connect_block(valid, validation_time),
        pqc::BlockError::kNone);
    EXPECT_EQ(chain.height(), 1U);
}

TEST(BlockchainTest, RejectsSerializedBlockAboveSizeLimit) {
    auto parameters = pqc::demo_chain_parameters();
    parameters.max_block_size_bytes = static_cast<std::uint32_t>(
        pqc::create_genesis_block(parameters).serialize().size());
    pqc::Blockchain chain(parameters);

    auto oversized = make_child(chain.tip(), parameters, 1);
    pqc::TransactionOutput additional_output;
    additional_output.value = 1;
    additional_output.address.fill(0x44);
    oversized.transactions.front().outputs.push_back(additional_output);
    remine(oversized);

    ASSERT_GT(
        oversized.serialize().size(),
        parameters.max_block_size_bytes);

    constexpr std::uint64_t validation_time =
        pqc::kGenesisTimestamp + 1'000;
    EXPECT_EQ(
        chain.connect_block(oversized, validation_time),
        pqc::BlockError::kBlockTooLarge);
    EXPECT_EQ(chain.height(), 0U);
    EXPECT_EQ(chain.utxo_size(), 1U);
}

TEST(BlockchainTest, AdjustsAndEnforcesDifficultyAtScheduledBoundary) {
    const auto parameters = pqc::demo_chain_parameters();
    pqc::Blockchain chain(parameters);
    const auto initial_bits = chain.tip().header.difficulty_bits;

    constexpr std::uint64_t validation_time =
        pqc::kGenesisTimestamp + 100'000;

    for (std::uint64_t height = 1; height < 20; ++height) {
        auto block = make_child(chain.tip(), parameters, height);
        block.header.timestamp = pqc::kGenesisTimestamp + height;
        ASSERT_EQ(block.header.difficulty_bits, initial_bits);
        remine(block);
        ASSERT_EQ(
            chain.connect_block(block, validation_time),
            pqc::BlockError::kNone);
    }

    ASSERT_EQ(chain.height(), 19U);
    const auto expected = pqc::calculate_retargeted_difficulty(
        initial_bits,
        19,
        200,
        parameters.pow_limit_bits);
    ASSERT_TRUE(expected.has_value());
    EXPECT_NE(*expected, initial_bits);
    EXPECT_EQ(chain.expected_difficulty(), *expected);

    auto stale = make_child(chain.tip(), parameters, 20);
    stale.header.timestamp = pqc::kGenesisTimestamp + 20;
    remine(stale);
    EXPECT_EQ(
        chain.connect_block(stale, validation_time),
        pqc::BlockError::kUnexpectedDifficulty);
    EXPECT_EQ(chain.height(), 19U);

    auto adjusted = stale;
    adjusted.header.difficulty_bits = *expected;
    remine(adjusted);
    EXPECT_EQ(
        chain.connect_block(adjusted, validation_time),
        pqc::BlockError::kNone);
    EXPECT_EQ(chain.height(), 20U);
}

TEST(BlockchainTest, RejectsUnsignedRegularTransaction) {
    auto parameters = pqc::demo_chain_parameters();
    parameters.coinbase_maturity = 0;
    parameters.genesis_destination_override = blockchain_test_address();

    pqc::Blockchain chain(parameters);
    auto block = make_child(chain.tip(), parameters, 1);
    auto transaction = make_test_spend(
        coinbase_outpoint(chain.tip()),
        parameters.initial_block_subsidy - 1,
        parameters.initial_block_subsidy);
    transaction.inputs.front().signature.clear();
    block.transactions.push_back(transaction);
    remine(block);

    const auto old_tip = chain.tip();
    EXPECT_EQ(chain.connect_block(block), pqc::BlockError::kUtxoValidationFailed);
    EXPECT_EQ(chain.height(), 0U);
    EXPECT_EQ(chain.tip(), old_tip);
    EXPECT_EQ(chain.utxo_size(), 1U);
}

TEST(BlockchainTest, RejectsSignatureFromWrongPrivateKey) {
    auto parameters = pqc::demo_chain_parameters();
    parameters.coinbase_maturity = 0;
    parameters.genesis_destination_override = blockchain_test_address();

    pqc::Blockchain chain(parameters);
    auto block = make_child(chain.tip(), parameters, 1);
    auto transaction = make_test_spend(
        coinbase_outpoint(chain.tip()),
        parameters.initial_block_subsidy - 1,
        parameters.initial_block_subsidy);
    const auto attacker_keys = blockchain_test_scheme().generate();
    transaction.inputs.front().signature = pqc::sign_transaction_input(
        blockchain_test_scheme(), attacker_keys.secret_key, parameters,
        transaction, 0, parameters.initial_block_subsidy);
    block.transactions.push_back(transaction);
    remine(block);

    EXPECT_EQ(chain.connect_block(block), pqc::BlockError::kUtxoValidationFailed);
    EXPECT_EQ(chain.height(), 0U);
    EXPECT_NE(chain.find_utxo(coinbase_outpoint(chain.tip())), nullptr);
}

TEST(BlockchainTest, AcceptsProperlySignedGenesisSpend) {
    auto parameters = pqc::demo_chain_parameters();
    parameters.coinbase_maturity = 0;
    parameters.genesis_destination_override = blockchain_test_address();

    pqc::Blockchain chain(parameters);
    auto block = make_child(chain.tip(), parameters, 1);
    block.transactions.push_back(make_test_spend(
        coinbase_outpoint(chain.tip()),
        parameters.initial_block_subsidy - 1,
        parameters.initial_block_subsidy));
    remine(block);

    EXPECT_EQ(chain.connect_block(block), pqc::BlockError::kNone);
    EXPECT_EQ(chain.height(), 1U);
    EXPECT_EQ(chain.find_utxo(coinbase_outpoint(chain.block_at(0))), nullptr);
}
