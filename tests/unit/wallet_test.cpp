#include "pqc/wallet.hpp"

#include "pqc/genesis.hpp"
#include "pqc/pow.hpp"
#include "pqc/transaction_auth.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>

namespace {

pqc::Block make_reward_block(
    const pqc::Blockchain& chain,
    const pqc::Hash256& destination) {

    pqc::Block block;
    const auto next_height =
        static_cast<std::uint64_t>(chain.height() + 1);

    block.header.version = 1;
    block.header.previous_hash = chain.tip().hash();
    block.header.timestamp =
        chain.tip().header.timestamp +
        chain.parameters().target_block_time_seconds;
    block.header.difficulty_bits =
        chain.expected_difficulty();

    block.transactions.push_back(
        pqc::make_coinbase_transaction(
            chain.parameters().initial_block_subsidy,
            destination,
            next_height));

    block.header.merkle_root = block.computed_merkle_root();

    const auto mined = pqc::mine_block_header(
        block.header,
        1'000'000);

    if (!mined) {
        throw std::runtime_error("Wallet test mining failed");
    }

    block.header = *mined;
    return block;
}

pqc::Block make_payment_block(
    const pqc::Blockchain& chain,
    const pqc::Hash256& miner_destination,
    const pqc::Transaction& payment,
    std::uint64_t fee) {

    auto block = make_reward_block(
        chain,
        miner_destination);

    block.transactions.push_back(payment);

    // Miner receives subsidy plus the payment's actual fee.
    block.transactions.front().outputs.front().value =
        chain.parameters().initial_block_subsidy + fee;

    block.header.merkle_root = block.computed_merkle_root();

    const auto mined = pqc::mine_block_header(
        block.header,
        1'000'000);

    if (!mined) {
        throw std::runtime_error("Wallet payment-block mining failed");
    }

    block.header = *mined;
    return block;
}

} // namespace

TEST(WalletTest, CreatesDistinctOwnedAddresses) {
    pqc::Wallet wallet;

    const auto first = wallet.create_address();
    const auto second = wallet.create_address();

    EXPECT_NE(first, second);
    EXPECT_EQ(wallet.key_count(), 2U);
    EXPECT_NE(first, pqc::Hash256{});
    EXPECT_NE(second, pqc::Hash256{});
}

TEST(WalletTest, FindsBalanceOnlyAfterCoinbaseMatures) {
    auto parameters = pqc::demo_chain_parameters();
    parameters.coinbase_maturity = 1;

    pqc::Blockchain chain(parameters);
    pqc::Wallet wallet(parameters);

    const auto address = wallet.create_address();

    EXPECT_EQ(wallet.spendable_balance(chain), 0U);

    const auto reward = make_reward_block(chain, address);

    ASSERT_EQ(
        chain.connect_block(reward),
        pqc::BlockError::kNone);

    // At height 1, the reward is not yet spendable for height 2.
    EXPECT_EQ(wallet.spendable_balance(chain), 0U);
    EXPECT_TRUE(wallet.spendable_utxos(chain).empty());

    const auto second = make_reward_block(
        chain,
        pqc::genesis_destination());

    ASSERT_EQ(
        chain.connect_block(second),
        pqc::BlockError::kNone);

    // At height 2, the height-1 reward can be spent in height 3.
    EXPECT_EQ(
        wallet.spendable_balance(chain),
        parameters.initial_block_subsidy);
}

TEST(WalletTest, BuildsValidPaymentWithChange) {
    auto parameters = pqc::demo_chain_parameters();
    parameters.coinbase_maturity = 0;

    pqc::Blockchain chain(parameters);
    pqc::Wallet wallet(parameters);

    const auto wallet_address = wallet.create_address();
    const auto reward = make_reward_block(chain, wallet_address);

    ASSERT_EQ(
        chain.connect_block(reward),
        pqc::BlockError::kNone);

    pqc::Hash256 recipient{};
    recipient.fill(0x42);

    constexpr std::uint64_t payment_amount = 100;
    constexpr std::uint64_t fee = 5;

    const auto built = wallet.build_payment(
        chain,
        recipient,
        payment_amount,
        fee);

    ASSERT_EQ(built.error, pqc::WalletError::kNone);
    ASSERT_TRUE(built.transaction.has_value());

    const auto& transaction = *built.transaction;

    ASSERT_EQ(transaction.inputs.size(), 1U);
    ASSERT_EQ(transaction.outputs.size(), 2U);

    EXPECT_EQ(transaction.outputs[0].value, payment_amount);
    EXPECT_EQ(transaction.outputs[0].address, recipient);

    const auto expected_change =
        parameters.initial_block_subsidy - payment_amount - fee;

    EXPECT_EQ(transaction.outputs[1].value, expected_change);
    EXPECT_EQ(transaction.outputs[1].address, wallet_address);
    EXPECT_EQ(built.fee, fee);

    // Independently verify the wallet-created authorization.
    const pqc::OutPoint spent_outpoint{
        reward.transactions.front().id(),
        0
    };

    const auto* spent_entry = chain.find_utxo(spent_outpoint);
    ASSERT_NE(spent_entry, nullptr);

    EXPECT_EQ(
        pqc::verify_transaction_input_authorization(
            parameters,
            transaction,
            0,
            spent_entry->output),
        pqc::AuthorizationError::kNone);
}

TEST(WalletTest, RejectsInsufficientFundsAndZeroPayment) {
    auto parameters = pqc::demo_chain_parameters();
    parameters.coinbase_maturity = 0;

    pqc::Blockchain chain(parameters);
    pqc::Wallet wallet(parameters);

    const auto address = wallet.create_address();
    const auto reward = make_reward_block(chain, address);

    ASSERT_EQ(
        chain.connect_block(reward),
        pqc::BlockError::kNone);

    pqc::Hash256 recipient{};
    recipient.fill(0x42);

    auto result = wallet.build_payment(
        chain,
        recipient,
        parameters.initial_block_subsidy,
        1);

    EXPECT_EQ(result.error, pqc::WalletError::kInsufficientFunds);
    EXPECT_FALSE(result.transaction.has_value());

    result = wallet.build_payment(
        chain,
        recipient,
        0,
        0);

    EXPECT_EQ(result.error, pqc::WalletError::kInvalidAmount);
}

TEST(WalletTest, PaymentCanBeConnectedAndUpdatesBalance) {
    auto parameters = pqc::demo_chain_parameters();
    parameters.coinbase_maturity = 0;

    pqc::Blockchain chain(parameters);
    pqc::Wallet wallet(parameters);

    const auto wallet_address = wallet.create_address();
    const auto initial_reward =
        make_reward_block(chain, wallet_address);

    ASSERT_EQ(
        chain.connect_block(initial_reward),
        pqc::BlockError::kNone);

    const auto initial_balance =
        wallet.spendable_balance(chain);

    pqc::Hash256 recipient{};
    recipient.fill(0x42);

    constexpr std::uint64_t amount = 1'000;
    constexpr std::uint64_t fee = 10;

    const auto built = wallet.build_payment(
        chain,
        recipient,
        amount,
        fee);

    ASSERT_EQ(built.error, pqc::WalletError::kNone);
    ASSERT_TRUE(built.transaction.has_value());

    const auto payment_block = make_payment_block(
        chain,
        pqc::genesis_destination(),
        *built.transaction,
        fee);

    ASSERT_EQ(
        chain.connect_block(payment_block),
        pqc::BlockError::kNone);

    // Original output was consumed; only the change remains wallet-owned.
    EXPECT_EQ(
        wallet.spendable_balance(chain),
        initial_balance - amount - fee);
}