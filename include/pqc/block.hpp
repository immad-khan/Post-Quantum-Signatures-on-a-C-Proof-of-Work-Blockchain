#pragma once

#include "pqc/block_header.hpp"
#include "pqc/transaction.hpp"
#include "pqc/types.hpp"

#include <span>
#include <vector>

namespace pqc {

struct Block {
    BlockHeader header;
    std::vector<Transaction> transactions;

    // Encodes the header, transaction count, and full transactions.
    [[nodiscard]] Bytes serialize() const;

    // Decodes exactly one block. This is structural validation only.
    [[nodiscard]] static Block deserialize(
        std::span<const Byte> input);

    // The block ID is its header hash.
    [[nodiscard]] Hash256 hash() const;

    // Transaction IDs are calculated in their current block order.
    [[nodiscard]] std::vector<Hash256> transaction_ids() const;

    // Recomputes the Merkle root from the current transactions.
    [[nodiscard]] Hash256 computed_merkle_root() const;

    [[nodiscard]] bool has_valid_merkle_root() const;

    bool operator==(const Block&) const = default;
};

} // namespace pqc