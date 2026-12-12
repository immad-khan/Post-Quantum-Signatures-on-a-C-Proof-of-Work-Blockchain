#include "pqc/difficulty.hpp"

#include <openssl/bn.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>

namespace pqc {
namespace {

using BigNumber =
    std::unique_ptr<BIGNUM, decltype(&BN_free)>;

using BigNumberContext =
    std::unique_ptr<BN_CTX, decltype(&BN_CTX_free)>;

BigNumber new_number() {
    BigNumber number{BN_new(), &BN_free};

    if (!number) {
        throw std::runtime_error(
            "Failed to allocate OpenSSL BIGNUM");
    }

    return number;
}

BigNumber number_from_bytes(std::span<const Byte> bytes) {
    BigNumber number{
        BN_bin2bn(
            bytes.data(),
            static_cast<int>(bytes.size()),
            nullptr),
        &BN_free
    };

    if (!number) {
        throw std::runtime_error(
            "Failed to convert bytes to OpenSSL BIGNUM");
    }

    return number;
}

BigNumber number_from_u64(std::uint64_t value) {
    std::array<Byte, 8> encoded{};

    for (std::size_t i = 0; i < encoded.size(); ++i) {
        encoded[encoded.size() - 1 - i] =
            static_cast<Byte>(value & 0xffU);
        value >>= 8U;
    }

    return number_from_bytes(encoded);
}

} // namespace

std::optional<std::uint32_t> encode_compact_target(
    const Target256& target) noexcept {

    std::size_t first = 0;

    while (first < target.size() && target[first] == 0) {
        ++first;
    }

    if (first == target.size()) {
        return std::nullopt;
    }

    std::size_t significant_size = target.size() - first;
    std::uint32_t exponent =
        static_cast<std::uint32_t>(significant_size);

    std::uint32_t coefficient = 0;

    if (significant_size <= 3) {
        for (std::size_t i = 0; i < significant_size; ++i) {
            coefficient =
                (coefficient << 8U) |
                target[first + i];
        }

        coefficient <<= 8U * (3U - significant_size);
    } else {
        coefficient =
            (static_cast<std::uint32_t>(target[first]) << 16U) |
            (static_cast<std::uint32_t>(target[first + 1]) << 8U) |
            static_cast<std::uint32_t>(target[first + 2]);
    }

    // Avoid setting the compact representation's reserved sign bit.
    if ((coefficient & 0x00800000U) != 0) {
        coefficient >>= 8U;
        ++exponent;
    }

    return (exponent << 24U) |
           (coefficient & 0x007fffffU);
}

std::optional<std::uint32_t>
calculate_retargeted_difficulty(
    std::uint32_t previous_bits,
    std::uint64_t actual_timespan,
    std::uint64_t expected_timespan,
    std::uint32_t pow_limit_bits) {

    if (expected_timespan == 0) {
        return std::nullopt;
    }

    const auto previous_target =
        decode_compact_target(previous_bits);

    const auto pow_limit =
        decode_compact_target(pow_limit_bits);

    if (!previous_target || !pow_limit) {
        return std::nullopt;
    }

    // Clamp the timespan so one adjustment changes the target by at most 4x.
    const std::uint64_t minimum_timespan =
        std::max<std::uint64_t>(1, expected_timespan / 4);

    const std::uint64_t maximum_timespan =
        expected_timespan >
                std::numeric_limits<std::uint64_t>::max() / 4
            ? std::numeric_limits<std::uint64_t>::max()
            : expected_timespan * 4;

    const std::uint64_t clamped_timespan =
        std::clamp(
            actual_timespan,
            minimum_timespan,
            maximum_timespan);

    auto target_number = number_from_bytes(*previous_target);
    auto actual_number = number_from_u64(clamped_timespan);
    auto expected_number = number_from_u64(expected_timespan);

    auto scaled_target = new_number();
    auto adjusted_target = new_number();

    BigNumberContext context{BN_CTX_new(), &BN_CTX_free};

    if (!context) {
        throw std::runtime_error(
            "Failed to allocate OpenSSL BIGNUM context");
    }

    if (BN_mul(
            scaled_target.get(),
            target_number.get(),
            actual_number.get(),
            context.get()) != 1) {
        throw std::runtime_error(
            "OpenSSL target multiplication failed");
    }

    if (BN_div(
            adjusted_target.get(),
            nullptr,
            scaled_target.get(),
            expected_number.get(),
            context.get()) != 1) {
        throw std::runtime_error(
            "OpenSSL target division failed");
    }

    Target256 result{};

    if (BN_is_zero(adjusted_target.get())) {
        // Never allow difficulty adjustment to produce a zero target.
        result.back() = 1;
    } else if (BN_num_bytes(adjusted_target.get()) > result.size()) {
        result = *pow_limit;
    } else {
        if (BN_bn2binpad(
                adjusted_target.get(),
                result.data(),
                static_cast<int>(result.size())) !=
            static_cast<int>(result.size())) {
            throw std::runtime_error(
                "Failed to serialize adjusted difficulty target");
        }

        // Arrays are big-endian, so lexicographical comparison is numeric.
        if (result > *pow_limit) {
            result = *pow_limit;
        }
    }

    return encode_compact_target(result);
}

} // namespace pqc