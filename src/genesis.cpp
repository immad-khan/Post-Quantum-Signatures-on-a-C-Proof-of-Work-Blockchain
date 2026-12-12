#include "pqc/genesis.hpp"

#include "pqc/crypto/sha256.hpp"
#include "pqc/pow.hpp"

#include <span>
#include <stdexcept>
#include <string_view>

namespace pqc {
namespace {

constexpr std::uint64_t kGenesisMiningAttempts = 1'000'000;

} // namespace

bool is_coinbase_transaction(
    const Transaction& transaction) noexcept {

    if (transaction.inputs.size() != 1) {
        return false;
    }

    const auto& previous =
        transaction.inputs.front().previous_output;

    return previous.transaction_id == Hash256{} &&
           previous.output_index == kCoinbaseOutputIndex;
}

Transaction make_coinbase_transaction(
    std::uint64_t value,
    const Hash256& destination) {

    Transaction transaction;

    transaction.version = 1;
    transaction.scheme_id = SchemeId::kSecp256k1;
    transaction.lock_time = 0;

    TransactionInput input;
    input.previous_output.transaction_id = Hash256{};
    input.previous_output.output_index = kCoinbaseOutputIndex;

    // Coinbase inputs do not spend an existing output and have no signature.
    input.public_key.clear();
    input.signature.clear();

    TransactionOutput output;
    output.value = value;
    output.address = destination;

    transaction.inputs.push_back(input);
    transaction.outputs.push_back(output);

    return transaction;
}

Hash256 genesis_destination() {
    constexpr std::string_view destination_text =
        "pqc-blockchain-lab:genesis-destination:v1";

    const auto* data =
        reinterpret_cast<const Byte*>(destination_text.data());

    return sha256(
        std::span<const Byte>{data, destination_text.size()});
}

Block create_genesis_block(const ChainParameters& parameters) {
    Block genesis;

    genesis.header.version = 1;
    genesis.header.previous_hash = Hash256{};
    genesis.header.timestamp = kGenesisTimestamp;
    genesis.header.difficulty_bits =
        parameters.initial_difficulty_bits;
    genesis.header.nonce = 0;

    genesis.transactions.push_back(
        make_coinbase_transaction(
            parameters.initial_block_subsidy,
            genesis_destination()));

    genesis.header.merkle_root =
        genesis.computed_merkle_root();

    const auto mined = mine_block_header(
        genesis.header,
        kGenesisMiningAttempts);

    if (!mined) {
        throw std::runtime_error(
            "Failed to mine genesis block within the attempt limit");
    }

    genesis.header = *mined;

    return genesis;
}

} // namespace pqc