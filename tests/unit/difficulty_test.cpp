#include "pqc/difficulty.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>

namespace {

pqc::Target256 target_from_u64(std::uint64_t value) {
    pqc::Target256 target{};
    for (std::size_t i = 0; i < 8; ++i) {
        target[target.size() - 1 - i] =
            static_cast<pqc::Byte>(value & 0xffU);
        value >>= 8U;
    }
    return target;
}

} // namespace

TEST(CompactEncodingTest, RoundTripsCanonicalDifficulty) {
    const std::uint32_t values[]{
        0x1d00ffffU,
        0x2000ffffU,
        0x207fffffU
    };

    for (const auto bits : values) {
        const auto target = pqc::decode_compact_target(bits);
        ASSERT_TRUE(target.has_value());
        const auto encoded = pqc::encode_compact_target(*target);
        ASSERT_TRUE(encoded.has_value());
        EXPECT_EQ(*encoded, bits);
    }
}

TEST(CompactEncodingTest, EncodesSmallTargetWithoutChangingValue) {
    auto target = pqc::Target256{};
    target.back() = 1;
    const auto encoded = pqc::encode_compact_target(target);
    ASSERT_TRUE(encoded.has_value());
    EXPECT_EQ(*encoded, 0x01010000U);
    const auto decoded = pqc::decode_compact_target(*encoded);
    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(*decoded, target);
}

TEST(RetargetTest, UnchangedTimespanPreservesTarget) {
    const auto previous = pqc::encode_compact_target(target_from_u64(1'000));
    ASSERT_TRUE(previous.has_value());
    const auto adjusted = pqc::calculate_retargeted_difficulty(
        *previous, 100, 100, 0x207fffffU);
    ASSERT_TRUE(adjusted.has_value());
    EXPECT_EQ(*pqc::decode_compact_target(*adjusted), target_from_u64(1'000));
}

TEST(RetargetTest, ScalesTargetForFastAndSlowBlocks) {
    const auto previous = pqc::encode_compact_target(target_from_u64(1'000));
    ASSERT_TRUE(previous.has_value());
    const auto faster = pqc::calculate_retargeted_difficulty(
        *previous, 25, 100, 0x207fffffU);
    const auto slower = pqc::calculate_retargeted_difficulty(
        *previous, 400, 100, 0x207fffffU);
    ASSERT_TRUE(faster.has_value());
    ASSERT_TRUE(slower.has_value());
    EXPECT_EQ(*pqc::decode_compact_target(*faster), target_from_u64(250));
    EXPECT_EQ(*pqc::decode_compact_target(*slower), target_from_u64(4'000));
}

TEST(RetargetTest, ClampsAdjustmentToFactorFour) {
    const auto previous = pqc::encode_compact_target(target_from_u64(1'000));
    ASSERT_TRUE(previous.has_value());
    const auto at_fast_limit = pqc::calculate_retargeted_difficulty(
        *previous, 25, 100, 0x207fffffU);
    const auto beyond_fast_limit = pqc::calculate_retargeted_difficulty(
        *previous, 0, 100, 0x207fffffU);
    const auto at_slow_limit = pqc::calculate_retargeted_difficulty(
        *previous, 400, 100, 0x207fffffU);
    const auto beyond_slow_limit = pqc::calculate_retargeted_difficulty(
        *previous, 100'000, 100, 0x207fffffU);
    EXPECT_EQ(at_fast_limit, beyond_fast_limit);
    EXPECT_EQ(at_slow_limit, beyond_slow_limit);
}

TEST(RetargetTest, NeverExceedsPowLimit) {
    const auto previous = pqc::encode_compact_target(target_from_u64(1'000));
    const auto limit = pqc::encode_compact_target(target_from_u64(2'000));
    ASSERT_TRUE(previous.has_value());
    ASSERT_TRUE(limit.has_value());
    const auto adjusted = pqc::calculate_retargeted_difficulty(
        *previous, 400, 100, *limit);
    ASSERT_TRUE(adjusted.has_value());
    EXPECT_EQ(*pqc::decode_compact_target(*adjusted), target_from_u64(2'000));
}

TEST(RetargetTest, RejectsInvalidInputs) {
    const auto previous = pqc::encode_compact_target(target_from_u64(1'000));
    ASSERT_TRUE(previous.has_value());
    EXPECT_FALSE(pqc::calculate_retargeted_difficulty(
        0, 100, 100, 0x207fffffU).has_value());
    EXPECT_FALSE(pqc::calculate_retargeted_difficulty(
        *previous, 100, 0, 0x207fffffU).has_value());
    EXPECT_FALSE(pqc::calculate_retargeted_difficulty(
        *previous, 100, 100, 0).has_value());
}
