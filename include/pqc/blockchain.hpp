#pragma once

#include "pqc/block.hpp"
#include "pqc/chain_params.hpp"

#include <cstddef>
#include <vector>

namespace pqc {

enum class BlockError {
    kNone,
    kEmptyBlock,
    kMissingCoinbase,
    kAdditionalCoinbase,
    kInvalidMerkleRoot,
    kInvalidProofOfWork,
    kUnsupportedVersion,
    kWrongPreviousHash,
    kUnexpectedDifficulty
};

[[nodiscard]] const char* block_error_message(
    BlockError error) noexcept;

// Checks properties that do not require a parent block or UTXO state.
[[nodiscard]] BlockError validate_block_contents(
    const Block& block);

class Blockchain {
public:
    explicit Blockchain(
        ChainParameters parameters = demo_chain_parameters());

    // Returns kNone after connecting the block.
    // On failure, returns an error and leaves the chain unchanged.
    [[nodiscard]] BlockError connect_block(const Block& block);

    [[nodiscard]] std::size_t height() const noexcept;
    [[nodiscard]] const Block& tip() const noexcept;
    [[nodiscard]] const Block& block_at(std::size_t height) const;
    [[nodiscard]] const ChainParameters& parameters() const noexcept;

private:
    ChainParameters parameters_;
    std::vector<Block> blocks_;
};

} // namespace pqc