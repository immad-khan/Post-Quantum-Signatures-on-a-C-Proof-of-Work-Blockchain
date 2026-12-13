#pragma once

#include "pqc/types.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
using namespace std;
namespace pqc {

struct BlockHeader {
    static constexpr std::size_t kSerializedSize = 88;

    std::uint32_t version = 1;
    Hash256 previous_hash{};
    Hash256 merkle_root{};
    uint64_t timestamp = 0;
    uint32_t difficulty_bits = 0;
    uint64_t nonce = 0;

    // Produces the canonical 88-byte representation.
    [[nodiscard]] Bytes serialize() const;

    // Decodes exactly one header.
    // Throws std::out_of_range for truncated input and
    // std::invalid_argument for trailing input.
    [[nodiscard]] static BlockHeader deserialize(
        std::span<const Byte> input);

    // Returns SHA256d of the canonical serialized header.
    [[nodiscard]] Hash256 hash() const;

    bool operator==(const BlockHeader&) const = default;
};

} // namespace pqc