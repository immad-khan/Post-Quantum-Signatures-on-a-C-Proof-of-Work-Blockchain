#include "pqc/blockchain.hpp"

#include "pqc/genesis.hpp"
#include "pqc/pow.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>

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
    const pqc::ChainParameters& parameters) {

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
            pqc::genesis_destination()));

    remine(child);
    return child;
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
        chain.tip(), chain.parameters());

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