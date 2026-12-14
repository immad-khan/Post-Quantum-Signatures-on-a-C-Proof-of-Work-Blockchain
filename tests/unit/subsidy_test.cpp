#include "pqc/subsidy.hpp"

#include "pqc/genesis.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <stdexcept>

TEST(BlockSubsidyTest, FollowsHalvingSchedule) {
    const auto parameters = pqc::demo_chain_parameters();
    EXPECT_EQ(pqc::calculate_block_subsidy(0, parameters), 5'000'000'000ULL);
    EXPECT_EQ(pqc::calculate_block_subsidy(9'999, parameters), 5'000'000'000ULL);
    EXPECT_EQ(pqc::calculate_block_subsidy(10'000, parameters), 2'500'000'000ULL);
    EXPECT_EQ(pqc::calculate_block_subsidy(20'000, parameters), 1'250'000'000ULL);
}

TEST(BlockSubsidyTest, EventuallyReachesZeroAndChecksSchedule) {
    auto parameters = pqc::demo_chain_parameters();
    parameters.halving_interval = 1;
    EXPECT_EQ(
        pqc::calculate_block_subsidy(63, parameters),
        parameters.initial_block_subsidy >> 63U);
    EXPECT_EQ(pqc::calculate_block_subsidy(64, parameters), 0U);
    EXPECT_EQ(
        pqc::calculate_block_subsidy(
            std::numeric_limits<std::uint64_t>::max(), parameters),
        0U);
    parameters.halving_interval = 0;
    EXPECT_THROW(
        pqc::calculate_block_subsidy(0, parameters),
        std::invalid_argument);
}

TEST(CoinbaseAmountTest, AllowsAtMostSubsidyPlusFees) {
    auto parameters = pqc::demo_chain_parameters();
    parameters.initial_block_subsidy = 100;
    pqc::Block block;
    block.transactions.push_back(
        pqc::make_coinbase_transaction(
            100, pqc::genesis_destination(), 0));

    EXPECT_TRUE(pqc::is_valid_coinbase_amount(block, 0, 0, parameters));
    block.transactions[0].outputs[0].value = 101;
    EXPECT_FALSE(pqc::is_valid_coinbase_amount(block, 0, 0, parameters));
    block.transactions[0].outputs[0].value = 110;
    EXPECT_TRUE(pqc::is_valid_coinbase_amount(block, 0, 10, parameters));
    block.transactions[0].outputs[0].value = 111;
    EXPECT_FALSE(pqc::is_valid_coinbase_amount(block, 0, 10, parameters));
}
