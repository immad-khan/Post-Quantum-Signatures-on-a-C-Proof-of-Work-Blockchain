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
    : parameters_(std::move(parameters)) {

    Block genesis = create_genesis_block(parameters_);

    const auto error = validate_block_contents(genesis);

    if (error != BlockError::kNone) {
        throw std::logic_error(
            std::string("Generated genesis block is invalid: ") +
            block_error_message(error));
    }

    blocks_.push_back(std::move(genesis));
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

    blocks_.push_back(block);
    return BlockError::kNone;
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

} // namespace pqc