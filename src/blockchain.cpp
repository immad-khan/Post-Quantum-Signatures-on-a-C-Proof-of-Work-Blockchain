#include "pqc/blockchain.hpp"

#include "pqc/genesis.hpp"
#include "pqc/pow.hpp"

#include <stdexcept>
#include <string>
#include <utility>

namespace pqc {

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

    Block genesis = create_genesis_block(parameters_);

    const auto error = validate_block_contents(genesis);

    if (error != BlockError::kNone) {
        throw std::logic_error(
            std::string("Generated genesis block is invalid: ") +
            block_error_message(error));
    }

    if (!coinbase_has_height_commitment(
            genesis.transactions.front(),
            0)) {
        throw std::logic_error(
            "Genesis coinbase has an invalid height commitment");
    }

    UtxoUndo undo;

    const auto utxo_error =
        utxo_.connect_block(genesis, 0, undo);

    if (utxo_error != UtxoError::kNone) {
        throw std::logic_error(
            std::string("Genesis UTXO initialization failed: ") +
            utxo_error_message(utxo_error));
    }

    blocks_.push_back(std::move(genesis));
    undo_logs_.push_back(std::move(undo));
}

BlockError Blockchain::connect_block(const Block& block) {
    const auto content_error = validate_block_contents(block);

    if (content_error != BlockError::kNone) {
        return content_error;
    }

    if (block.header.previous_hash != tip().hash()) {
        return BlockError::kWrongPreviousHash;
    }

    // Temporary fixed-difficulty rule until retargeting is implemented.
    if (block.header.difficulty_bits !=
        tip().header.difficulty_bits) {
        return BlockError::kUnexpectedDifficulty;
    }

    const auto next_height =
        static_cast<std::uint64_t>(blocks_.size());

    if (!coinbase_has_height_commitment(
            block.transactions.front(),
            next_height)) {
        return BlockError::kInvalidCoinbaseHeight;
    }

    UtxoUndo undo;

    const auto utxo_error =
        utxo_.connect_block(block, next_height, undo);

    if (utxo_error != UtxoError::kNone) {
        return BlockError::kUtxoValidationFailed;
    }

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

std::size_t Blockchain::utxo_size() const noexcept {
    return utxo_.size();
}

const UtxoEntry* Blockchain::find_utxo(
    const OutPoint& outpoint) const noexcept {

    return utxo_.find(outpoint);
}

} // namespace pqc
