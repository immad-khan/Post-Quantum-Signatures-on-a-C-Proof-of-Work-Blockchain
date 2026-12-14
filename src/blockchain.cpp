#include "pqc/blockchain.hpp"

#include "pqc/genesis.hpp"
#include "pqc/difficulty.hpp"
#include "pqc/pow.hpp"
#include "pqc/subsidy.hpp"

#include <algorithm>
#include <chrono>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace pqc {
namespace {

std::uint64_t current_unix_time() {
    const auto elapsed =
        std::chrono::system_clock::now().time_since_epoch();
    const auto seconds =
        std::chrono::duration_cast<std::chrono::seconds>(elapsed).count();
    return seconds > 0 ? static_cast<std::uint64_t>(seconds) : 0;
}

} // namespace

const char* block_error_message(BlockError error) noexcept {
    switch (error) {
        case BlockError::kNone:
            return "no error";
        case BlockError::kEmptyBlock:
            return "block contains no transactions";
        case BlockError::kMissingCoinbase:
            return "first transaction is not a coinbase";
        case BlockError::kAdditionalCoinbase:
            return "block contains an additional coinbase";
        case BlockError::kInvalidMerkleRoot:
            return "block has an invalid Merkle root";
        case BlockError::kInvalidProofOfWork:
            return "block has invalid proof of work";
        case BlockError::kUnsupportedVersion:
            return "block header version is unsupported";
        case BlockError::kWrongPreviousHash:
            return "block does not extend the active-chain tip";
        case BlockError::kUnexpectedDifficulty:
            return "block difficulty does not match its parent";
        case BlockError::kInvalidCoinbaseHeight:
            return "coinbase does not commit to the block height";
        case BlockError::kUtxoValidationFailed:
            return "block failed UTXO validation";
        case BlockError::kCoinbaseExceedsAllowance:
            return "coinbase exceeds subsidy plus transaction fees";
        case BlockError::kTimestampNotAfterMedian:
            return "block timestamp is not later than median time past";
        case BlockError::kTimestampTooFarInFuture:
            return "block timestamp is too far in the future";
        case BlockError::kBlockTooLarge:
            return "serialized block exceeds the configured size limit";
    }

    return "unknown block error";
}

BlockError validate_block_contents(const Block& block) {
    if (block.header.version != 1) {
        return BlockError::kUnsupportedVersion;
    }

    if (block.transactions.empty()) {
        return BlockError::kEmptyBlock;
    }

    if (!is_coinbase_transaction(block.transactions.front())) {
        return BlockError::kMissingCoinbase;
    }

    for (std::size_t i = 1; i < block.transactions.size(); ++i) {
        if (is_coinbase_transaction(block.transactions[i])) {
            return BlockError::kAdditionalCoinbase;
        }
    }

    if (!block.has_valid_merkle_root()) {
        return BlockError::kInvalidMerkleRoot;
    }

    if (!has_valid_proof_of_work(block.header)) {
        return BlockError::kInvalidProofOfWork;
    }

    return BlockError::kNone;
}

Blockchain::Blockchain(ChainParameters parameters)
    : parameters_(std::move(parameters)),
      utxo_(parameters_.coinbase_maturity) {

    if (parameters_.halving_interval == 0) {
        throw std::invalid_argument(
            "Blockchain halving interval cannot be zero");
    }

    if (parameters_.difficulty_adjustment_interval == 0 ||
        parameters_.target_block_time_seconds == 0) {
        throw std::invalid_argument(
            "Difficulty interval and target block time must be nonzero");
    }

    const auto initial_target =
        decode_compact_target(parameters_.initial_difficulty_bits);
    const auto pow_limit =
        decode_compact_target(parameters_.pow_limit_bits);

    if (!initial_target || !pow_limit) {
        throw std::invalid_argument(
            "Initial difficulty or proof-of-work limit is invalid");
    }

    if (*initial_target > *pow_limit) {
        throw std::invalid_argument(
            "Initial target exceeds the proof-of-work limit");
    }

    Block genesis = create_genesis_block(parameters_);

    const auto error = validate_block_contents(genesis);

    if (error != BlockError::kNone) {
        throw std::logic_error(
            std::string("Generated genesis block is invalid: ") +
            block_error_message(error));
    }

    if (genesis.serialize().size() >
        parameters_.max_block_size_bytes) {
        throw std::logic_error(
            "Genesis block exceeds the configured block-size limit");
    }

    if (!coinbase_has_height_commitment(
            genesis.transactions.front(),
            0)) {
        throw std::logic_error(
            "Genesis coinbase has an invalid height commitment");
    }

    UtxoUndo undo;
    std::uint64_t genesis_fees = 0;

    const auto utxo_error =
        utxo_.connect_block(
            genesis, 0, parameters_, undo, &genesis_fees);

    if (utxo_error != UtxoError::kNone) {
        throw std::logic_error(
            std::string("Genesis UTXO initialization failed: ") +
            utxo_error_message(utxo_error));
    }

    if (!is_valid_coinbase_amount(
            genesis, 0, genesis_fees, parameters_)) {
        throw std::logic_error(
            "Genesis coinbase exceeds its allowed subsidy");
    }

    blocks_.push_back(std::move(genesis));
    undo_logs_.push_back(std::move(undo));
}

BlockError Blockchain::connect_block(const Block& block) {
    return connect_block(block, current_unix_time());
}

BlockError Blockchain::connect_block(
    const Block& block,
    std::uint64_t current_time) {
    const auto content_error = validate_block_contents(block);

    if (content_error != BlockError::kNone) {
        return content_error;
    }

    if (block.serialize().size() >
        parameters_.max_block_size_bytes) {
        return BlockError::kBlockTooLarge;
    }

    if (block.header.previous_hash != tip().hash()) {
        return BlockError::kWrongPreviousHash;
    }

    if (block.header.difficulty_bits != expected_difficulty()) {
        return BlockError::kUnexpectedDifficulty;
    }

    if (block.header.timestamp <= median_time_past()) {
        return BlockError::kTimestampNotAfterMedian;
    }

    if (block.header.timestamp > current_time &&
        block.header.timestamp - current_time >
            parameters_.max_future_block_time_seconds) {
        return BlockError::kTimestampTooFarInFuture;
    }

    const auto next_height =
        static_cast<std::uint64_t>(blocks_.size());

    if (!coinbase_has_height_commitment(
            block.transactions.front(),
            next_height)) {
        return BlockError::kInvalidCoinbaseHeight;
    }

    // Work on a candidate copy so a bad coinbase cannot modify chain state.
    UtxoSet candidate_utxo = utxo_;
    UtxoUndo undo;
    std::uint64_t total_fees = 0;

    const auto utxo_error =
        candidate_utxo.connect_block(
            block, next_height, parameters_, undo, &total_fees);

    if (utxo_error != UtxoError::kNone) {
        return BlockError::kUtxoValidationFailed;
    }

    if (!is_valid_coinbase_amount(
            block, next_height, total_fees, parameters_)) {
        return BlockError::kCoinbaseExceedsAllowance;
    }

    utxo_ = std::move(candidate_utxo);
    blocks_.push_back(block);
    undo_logs_.push_back(std::move(undo));
    return BlockError::kNone;
}

bool Blockchain::disconnect_tip() {
    if (blocks_.size() <= 1) {
        return false;
    }

    utxo_.disconnect_tip(undo_logs_.back());
    undo_logs_.pop_back();
    blocks_.pop_back();

    return true;
}

std::size_t Blockchain::height() const noexcept {
    // The constructor establishes the nonempty-chain invariant.
    return blocks_.size() - 1;
}

const Block& Blockchain::tip() const noexcept {
    return blocks_.back();
}

const Block& Blockchain::block_at(std::size_t height) const {
    return blocks_.at(height);
}

const ChainParameters& Blockchain::parameters() const noexcept {
    return parameters_;
}

std::uint32_t Blockchain::expected_difficulty() const {
    const auto next_height =
        static_cast<std::uint64_t>(blocks_.size());
    const auto interval =
        static_cast<std::uint64_t>(parameters_.difficulty_adjustment_interval);

    if (next_height % interval != 0) {
        return tip().header.difficulty_bits;
    }

    if (parameters_.target_block_time_seconds >
        std::numeric_limits<std::uint64_t>::max() / interval) {
        throw std::overflow_error(
            "Expected difficulty timespan overflows uint64");
    }

    const auto expected_timespan =
        parameters_.target_block_time_seconds * interval;
    const auto first_index =
        static_cast<std::size_t>(next_height - interval);
    const auto last_index =
        static_cast<std::size_t>(next_height - 1);
    const auto first_time = blocks_[first_index].header.timestamp;
    const auto last_time = blocks_[last_index].header.timestamp;
    const auto actual_timespan =
        last_time >= first_time ? last_time - first_time : 0;

    const auto adjusted = calculate_retargeted_difficulty(
        tip().header.difficulty_bits,
        actual_timespan,
        expected_timespan,
        parameters_.pow_limit_bits);

    if (!adjusted) {
        throw std::logic_error(
            "Unable to calculate the next difficulty target");
    }

    return *adjusted;
}

std::size_t Blockchain::utxo_size() const noexcept {
    return utxo_.size();
}

const UtxoEntry* Blockchain::find_utxo(
    const OutPoint& outpoint) const noexcept {

    return utxo_.find(outpoint);
}

std::uint64_t Blockchain::median_time_past() const {
    const std::size_t count =
        std::min<std::size_t>(11, blocks_.size());
    const std::size_t first = blocks_.size() - count;

    std::vector<std::uint64_t> timestamps;
    timestamps.reserve(count);
    for (std::size_t i = first; i < blocks_.size(); ++i) {
        timestamps.push_back(blocks_[i].header.timestamp);
    }

    std::sort(timestamps.begin(), timestamps.end());
    return timestamps[timestamps.size() / 2];
}

} // namespace pqc
