#include "pqc/pow.hpp"

#include <algorithm>
#include <cstddef>
#include <stdexcept>

namespace pqc {

std::optional<Target256> decode_compact_target(
    std::uint32_t bits) noexcept {

    constexpr std::uint32_t kSignBit = 0x00800000U;
    constexpr std::uint32_t kCoefficientMask = 0x007fffffU;

    if ((bits & kSignBit) != 0) {
        return std::nullopt;
    }

    const std::uint32_t exponent = bits >> 24U;
    std::uint32_t coefficient = bits & kCoefficientMask;

    if (coefficient == 0) {
        return std::nullopt;
    }

    Target256 target{};

    if (exponent <= 3U) {
        const unsigned int shift = 8U * (3U - exponent);
        coefficient >>= shift;

        if (coefficient == 0) {
            return std::nullopt;
        }

        // Write the small integer into the least-significant target bytes.
        for (std::size_t i = 0;
             i < target.size() && coefficient != 0;
             ++i) {
            target[target.size() - 1U - i] =
                static_cast<Byte>(coefficient & 0xffU);

            coefficient >>= 8U;
        }

        return target;
    }

    const auto shift_bytes =
        static_cast<std::size_t>(exponent - 3U);

    // Coefficient is nonzero and at most 23 bits, so three bytes suffice.
    const std::array<Byte, 3> coefficient_bytes{
        static_cast<Byte>((coefficient >> 16U) & 0xffU),
        static_cast<Byte>((coefficient >> 8U) & 0xffU),
        static_cast<Byte>(coefficient & 0xffU)
    };

    std::size_t first_nonzero = 0;

    while (first_nonzero < coefficient_bytes.size() &&
           coefficient_bytes[first_nonzero] == 0) {
        ++first_nonzero;
    }

    const std::size_t coefficient_size =
        coefficient_bytes.size() - first_nonzero;

    // The target consists of the coefficient followed by zero bytes.
    const std::size_t required_size =
        coefficient_size + shift_bytes;

    if (required_size > target.size()) {
        return std::nullopt;
    }

    const std::size_t destination =
        target.size() - required_size;

    std::copy(
        coefficient_bytes.begin() + first_nonzero,
        coefficient_bytes.end(),
        target.begin() + destination);

    return target;
}

bool hash_meets_target(
    const Hash256& hash,
    const Target256& target) noexcept {

    for (std::size_t i = 0; i < hash.size(); ++i) {
        if (hash[i] < target[i]) {
            return true;
        }

        if (hash[i] > target[i]) {
            return false;
        }
    }

    // Equality is valid proof of work.
    return true;
}

bool has_valid_proof_of_work(const BlockHeader& header) {
    const auto target =
        decode_compact_target(header.difficulty_bits);

    if (!target) {
        return false;
    }

    return hash_meets_target(header.hash(), *target);
}

std::optional<BlockHeader> mine_block_header(
    BlockHeader header,
    std::uint64_t max_attempts) {

    const auto target =
        decode_compact_target(header.difficulty_bits);

    if (!target) {
        throw std::invalid_argument(
            "Cannot mine with an invalid compact target");
    }

    for (std::uint64_t attempt = 0;
         attempt < max_attempts;
         ++attempt) {

        if (hash_meets_target(header.hash(), *target)) {
            return header;
        }

        // Do not increment after the final permitted attempt.
        if (attempt + 1U < max_attempts) {
            ++header.nonce;
        }
    }

    return std::nullopt;
}

} // namespace pqc