#pragma once

#include "pqc/block.hpp"
#include "pqc/chain_params.hpp"
#include "pqc/utxo.hpp"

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
    kUnexpectedDifficulty,
    kInvalidCoinbaseHeight,
    kUtxoValidationFailed,
    kCoinbaseExceedsAllowance,
    kTimestampNotAfterMedian,
    kTimestampTooFarInFuture,
    kBlockTooLarge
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

    // On failure, neither the active chain nor its UTXO state changes.
    // Uses the system clock for the future-timestamp check.
    [[nodiscard]] BlockError connect_block(const Block& block);

    // Deterministic variant used by tests and callers with a known time.
    [[nodiscard]] BlockError connect_block(
        const Block& block,
        std::uint64_t current_unix_time);

    // Disconnects the active tip and restores its previous UTXO state.
    // Genesis cannot be disconnected.
    bool disconnect_tip();

    [[nodiscard]] std::size_t height() const noexcept;
    [[nodiscard]] const Block& tip() const noexcept;
    [[nodiscard]] const Block& block_at(std::size_t height) const;
    [[nodiscard]] const ChainParameters& parameters() const noexcept;

    // Expected compact difficulty for the next active-chain block.
    [[nodiscard]] std::uint32_t expected_difficulty() const;

    [[nodiscard]] std::size_t utxo_size() const noexcept;

    // The returned pointer is invalidated by subsequent chain mutations.
    [[nodiscard]] const UtxoEntry* find_utxo(
        const OutPoint& outpoint) const noexcept;

private:
    [[nodiscard]] std::uint64_t median_time_past() const;

    ChainParameters parameters_;
    std::vector<Block> blocks_;
    UtxoSet utxo_;
    std::vector<UtxoUndo> undo_logs_;
};

} // namespace pqc
