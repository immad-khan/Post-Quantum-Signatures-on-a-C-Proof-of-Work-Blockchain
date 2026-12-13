#include "pqc/pow.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>

TEST(CompactTargetTest, DecodesKnownTarget) {
    const auto target =
        pqc::decode_compact_target(0x1d00ffffU);

    ASSERT_TRUE(target.has_value());

    for (std::size_t i = 0; i < 4; ++i) {
        EXPECT_EQ((*target)[i], 0x00);
    }

    EXPECT_EQ((*target)[4], 0xff);
    EXPECT_EQ((*target)[5], 0xff);

    for (std::size_t i = 6; i < target->size(); ++i) {
        EXPECT_EQ((*target)[i], 0x00);
    }
}

TEST(CompactTargetTest, DecodesSmallTarget) {
    const auto target =
        pqc::decode_compact_target(0x03000001U);

    ASSERT_TRUE(target.has_value());

    for (std::size_t i = 0; i + 1 < target->size(); ++i) {
        EXPECT_EQ((*target)[i], 0x00);
    }

    EXPECT_EQ(target->back(), 0x01);
}

TEST(CompactTargetTest, RejectsInvalidValues) {
    const std::uint32_t invalid_values[]{
        0x00000000U, // Zero
        0x1d000000U, // Zero coefficient
        0x1d80ffffU, // Reserved sign bit
        0x01000001U, // Becomes zero after shifting
        0x23000001U  // Requires more than 256 bits
    };

    for (const auto bits : invalid_values) {
        SCOPED_TRACE(bits);
        EXPECT_FALSE(pqc::decode_compact_target(bits).has_value());
    }
}

TEST(ProofOfWorkTest, HashComparisonIncludesTargetBoundary) {
    pqc::Target256 target{};
    target[10] = 0x10;
    target[31] = 0x20;

    pqc::Hash256 hash = target;
    EXPECT_TRUE(pqc::hash_meets_target(hash, target));

    hash = target;
    hash[31] = 0x21;
    EXPECT_FALSE(pqc::hash_meets_target(hash, target));

    hash = target;
    hash[31] = 0x1f;
    EXPECT_TRUE(pqc::hash_meets_target(hash, target));

    // An earlier, more-significant byte takes precedence.
    hash = target;
    hash[0] = 0x01;
    EXPECT_FALSE(pqc::hash_meets_target(hash, target));
}

TEST(ProofOfWorkTest, RejectsInvalidDifficulty) {
    pqc::BlockHeader header;
    header.difficulty_bits = 0x1d000000U;

    EXPECT_FALSE(pqc::has_valid_proof_of_work(header));
}

TEST(ProofOfWorkTest, MinesValidHeaderDeterministically) {
    pqc::BlockHeader header;

    header.version = 7;
    header.previous_hash.fill(0x11);
    header.merkle_root.fill(0x34);
    header.timestamp = 1'700'000'000;
    header.difficulty_bits = 0x2000ffffU; // Easy test-only difficulty
    header.nonce = 0;

    constexpr std::uint64_t max_attempts = 1'000'000;

    const auto mined =
        pqc::mine_block_header(header, max_attempts);

    ASSERT_TRUE(mined.has_value());
    EXPECT_TRUE(pqc::has_valid_proof_of_work(*mined));

    // Mining must not alter any field except the nonce.
    EXPECT_EQ(mined->version, header.version);
    EXPECT_EQ(mined->previous_hash, header.previous_hash);
    EXPECT_EQ(mined->merkle_root, header.merkle_root);
    EXPECT_EQ(mined->timestamp, header.timestamp);
    EXPECT_EQ(mined->difficulty_bits, header.difficulty_bits);

    // The caller supplied the header by value, so it remains unchanged.
    EXPECT_EQ(header.nonce, 0U);

    // Identical input must produce the same mining result.
    const auto mined_again =
        pqc::mine_block_header(header, max_attempts);

    ASSERT_TRUE(mined_again.has_value());
    EXPECT_EQ(mined_again->nonce, mined->nonce);
    EXPECT_EQ(mined_again->hash(), mined->hash());
}

TEST(ProofOfWorkTest, StopsAfterAttemptLimit) {
    pqc::BlockHeader header;

    // This decodes to target 1, making success practically impossible
    // within the tiny attempt budget used by this test.
    header.difficulty_bits = 0x03000001U;

    EXPECT_FALSE(pqc::mine_block_header(header, 0).has_value());
    EXPECT_FALSE(pqc::mine_block_header(header, 4).has_value());
}

TEST(ProofOfWorkTest, MiningRejectsInvalidDifficulty) {
    pqc::BlockHeader header;
    header.difficulty_bits = 0;

    EXPECT_THROW(
        pqc::mine_block_header(header, 10),
        std::invalid_argument);
}