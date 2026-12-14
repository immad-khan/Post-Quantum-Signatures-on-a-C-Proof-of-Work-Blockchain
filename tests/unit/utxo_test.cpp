#include "pqc/utxo.hpp"

#include "pqc/genesis.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <utility>
#include <vector>

namespace {

pqc::Hash256 destination(pqc::Byte tag) {
    pqc::Hash256 result{};
    result.fill(tag);
    return result;
}

pqc::Transaction coinbase(
    std::uint64_t value,
    pqc::Byte tag) {

    return pqc::make_coinbase_transaction(
        value,
        destination(tag));
}

pqc::OutPoint first_output(
    const pqc::Transaction& transaction) {

    return pqc::OutPoint{transaction.id(), 0};
}

pqc::Transaction spend(
    const pqc::OutPoint& previous,
    std::uint64_t value,
    pqc::Byte tag) {

    pqc::Transaction transaction;

    pqc::TransactionInput input;
    input.previous_output = previous;

    // Ownership and signatures are intentionally not checked by this layer.
    input.public_key = {0xaa};
    input.signature = {0xbb};

    pqc::TransactionOutput output;
    output.value = value;
    output.address = destination(tag);

    transaction.inputs.push_back(input);
    transaction.outputs.push_back(output);

    return transaction;
}

pqc::Block make_block(
    std::vector<pqc::Transaction> transactions) {

    pqc::Block block;
    block.transactions = std::move(transactions);
    return block;
}

} // namespace

TEST(UtxoSetTest, CreatesAndRollsBackCoinbaseOutput) {
    pqc::UtxoSet set;
    const auto reward = coinbase(50, 1);
    const auto block = make_block({reward});
    pqc::UtxoUndo undo;

    EXPECT_EQ(
        set.connect_block(block, 0, undo),
        pqc::UtxoError::kNone);

    ASSERT_EQ(set.size(), 1U);

    const auto outpoint = first_output(reward);
    const auto* entry = set.find(outpoint);

    ASSERT_NE(entry, nullptr);
    EXPECT_EQ(entry->output.value, 50U);
    EXPECT_EQ(entry->created_height, 0U);
    EXPECT_TRUE(entry->coinbase);

    set.disconnect_tip(undo);

    EXPECT_EQ(set.size(), 0U);
    EXPECT_EQ(set.find(outpoint), nullptr);
}

TEST(UtxoSetTest, RejectsMissingPreviousOutputAtomically) {
    pqc::UtxoSet set;

    pqc::Hash256 missing_id{};
    missing_id.fill(0x42);

    const auto invalid = spend(
        pqc::OutPoint{missing_id, 0},
        1,
        2);

    const auto block = make_block({
        coinbase(50, 1),
        invalid
    });

    pqc::UtxoUndo undo;

    EXPECT_EQ(
        set.connect_block(block, 10, undo),
        pqc::UtxoError::kMissingOutput);

    EXPECT_EQ(set.size(), 0U);
    EXPECT_TRUE(undo.empty());
}

TEST(UtxoSetTest, EnforcesCoinbaseMaturity) {
    pqc::UtxoSet set(10);
    const auto reward = coinbase(50, 1);

    pqc::UtxoUndo initial_undo;

    ASSERT_EQ(
        set.connect_block(
            make_block({reward}),
            0,
            initial_undo),
        pqc::UtxoError::kNone);

    const auto attempted_spend = spend(
        first_output(reward),
        40,
        2);

    pqc::UtxoUndo undo;

    EXPECT_EQ(
        set.connect_block(
            make_block({
                coinbase(50, 3),
                attempted_spend
            }),
            9,
            undo),
        pqc::UtxoError::kImmatureCoinbase);

    ASSERT_EQ(set.size(), 1U);
    ASSERT_NE(set.find(first_output(reward)), nullptr);
}

TEST(UtxoSetTest, SpendsMatureCoinbaseAndCreatesNewOutput) {
    pqc::UtxoSet set(10);
    const auto reward = coinbase(50, 1);

    pqc::UtxoUndo initial_undo;

    ASSERT_EQ(
        set.connect_block(
            make_block({reward}),
            0,
            initial_undo),
        pqc::UtxoError::kNone);

    const auto payment = spend(
        first_output(reward),
        40,
        2); // Remaining 10 base units are the fee.

    pqc::UtxoUndo undo;

    EXPECT_EQ(
        set.connect_block(
            make_block({
                coinbase(50, 3),
                payment
            }),
            10,
            undo),
        pqc::UtxoError::kNone);

    EXPECT_EQ(set.find(first_output(reward)), nullptr);

    const auto* payment_entry =
        set.find(first_output(payment));

    ASSERT_NE(payment_entry, nullptr);
    EXPECT_EQ(payment_entry->output.value, 40U);
    EXPECT_FALSE(payment_entry->coinbase);
    EXPECT_EQ(payment_entry->created_height, 10U);
}

TEST(UtxoSetTest, RejectsDuplicateInputWithinTransaction) {
    pqc::UtxoSet set(0);
    const auto reward = coinbase(50, 1);

    pqc::UtxoUndo initial_undo;

    ASSERT_EQ(
        set.connect_block(
            make_block({reward}),
            0,
            initial_undo),
        pqc::UtxoError::kNone);

    auto duplicate = spend(
        first_output(reward),
        40,
        2);

    duplicate.inputs.push_back(duplicate.inputs.front());

    pqc::UtxoUndo undo;

    EXPECT_EQ(
        set.connect_block(
            make_block({
                coinbase(50, 3),
                duplicate
            }),
            1,
            undo),
        pqc::UtxoError::kDuplicateInput);

    ASSERT_NE(set.find(first_output(reward)), nullptr);
}

TEST(UtxoSetTest, RejectsBlockDoubleSpendWithoutPartialChanges) {
    pqc::UtxoSet set(0);
    const auto reward = coinbase(50, 1);

    pqc::UtxoUndo initial_undo;

    ASSERT_EQ(
        set.connect_block(
            make_block({reward}),
            0,
            initial_undo),
        pqc::UtxoError::kNone);

    const auto first_spend = spend(
        first_output(reward),
        40,
        2);

    const auto conflicting_spend = spend(
        first_output(reward),
        30,
        4);

    pqc::UtxoUndo undo;

    EXPECT_EQ(
        set.connect_block(
            make_block({
                coinbase(50, 5),
                first_spend,
                conflicting_spend
            }),
            1,
            undo),
        pqc::UtxoError::kMissingOutput);

    // Neither the new coinbase nor the first spend may remain applied.
    ASSERT_EQ(set.size(), 1U);
    ASSERT_NE(set.find(first_output(reward)), nullptr);
    EXPECT_EQ(set.find(first_output(first_spend)), nullptr);
}

TEST(UtxoSetTest, RejectsOverspending) {
    pqc::UtxoSet set(0);
    const auto reward = coinbase(50, 1);

    pqc::UtxoUndo initial_undo;

    ASSERT_EQ(
        set.connect_block(
            make_block({reward}),
            0,
            initial_undo),
        pqc::UtxoError::kNone);

    const auto overspend = spend(
        first_output(reward),
        51,
        2);

    pqc::UtxoUndo undo;

    EXPECT_EQ(
        set.connect_block(
            make_block({
                coinbase(50, 3),
                overspend
            }),
            1,
            undo),
        pqc::UtxoError::kOutputsExceedInputs);

    ASSERT_NE(set.find(first_output(reward)), nullptr);
}

TEST(UtxoSetTest, RejectsZeroValuedOutput) {
    pqc::UtxoSet set(0);
    const auto reward = coinbase(50, 1);

    pqc::UtxoUndo initial_undo;

    ASSERT_EQ(
        set.connect_block(
            make_block({reward}),
            0,
            initial_undo),
        pqc::UtxoError::kNone);

    const auto zero_output = spend(
        first_output(reward),
        0,
        2);

    pqc::UtxoUndo undo;

    EXPECT_EQ(
        set.connect_block(
            make_block({
                coinbase(50, 3),
                zero_output
            }),
            1,
            undo),
        pqc::UtxoError::kZeroOutputValue);

    ASSERT_NE(set.find(first_output(reward)), nullptr);
}

TEST(UtxoSetTest, UndoHandlesTransactionsChainedInsideOneBlock) {
    pqc::UtxoSet set(0);
    const auto initial_reward = coinbase(50, 1);

    pqc::UtxoUndo initial_undo;

    ASSERT_EQ(
        set.connect_block(
            make_block({initial_reward}),
            0,
            initial_undo),
        pqc::UtxoError::kNone);

    const auto first_payment = spend(
        first_output(initial_reward),
        40,
        2);

    // Spend an ordinary output created earlier in the same block.
    const auto second_payment = spend(
        first_output(first_payment),
        30,
        4);

    const auto block = make_block({
        coinbase(50, 5),
        first_payment,
        second_payment
    });

    pqc::UtxoUndo undo;

    ASSERT_EQ(
        set.connect_block(block, 1, undo),
        pqc::UtxoError::kNone);

    EXPECT_EQ(set.find(first_output(initial_reward)), nullptr);
    EXPECT_EQ(set.find(first_output(first_payment)), nullptr);
    ASSERT_NE(set.find(first_output(second_payment)), nullptr);
    EXPECT_EQ(set.size(), 2U); // New coinbase plus second payment.

    set.disconnect_tip(undo);

    ASSERT_EQ(set.size(), 1U);

    const auto* restored =
        set.find(first_output(initial_reward));

    ASSERT_NE(restored, nullptr);
    EXPECT_EQ(restored->output.value, 50U);
    EXPECT_EQ(set.find(first_output(second_payment)), nullptr);
}

TEST(UtxoSetTest, ReportsActualTransactionFees) {
    pqc::UtxoSet set(0);
    const auto reward = coinbase(50, 1);
    pqc::UtxoUndo initial_undo;

    ASSERT_EQ(
        set.connect_block(make_block({reward}), 0, initial_undo),
        pqc::UtxoError::kNone);

    const auto payment = spend(first_output(reward), 40, 2);
    pqc::UtxoUndo undo;
    std::uint64_t total_fees = 999;

    EXPECT_EQ(
        set.connect_block(
            make_block({coinbase(50, 3), payment}),
            1,
            undo,
            &total_fees),
        pqc::UtxoError::kNone);
    EXPECT_EQ(total_fees, 10U);
}
