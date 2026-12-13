#include "pqc/merkle.hpp"

#include "pqc/crypto/sha256.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

namespace {

pqc::Hash256 make_id(pqc::Byte seed) {
    pqc::Hash256 id{};

    for (std::size_t i = 0; i < id.size(); ++i) {
        id[i] = static_cast<pqc::Byte>(seed + i);
    }

    return id;
}

// Independent test helper for the specified parent-hash operation.
pqc::Hash256 hash_pair(
    const pqc::Hash256& left,
    const pqc::Hash256& right) {

    std::array<pqc::Byte, 64> combined{};

    std::copy(
        left.begin(),
        left.end(),
        combined.begin());

    std::copy(
        right.begin(),
        right.end(),
        combined.begin() + left.size());

    return pqc::sha256d(combined);
}

} // namespace

TEST(MerkleTest, EmptyInputReturnsZeroRoot) {
    const std::span<const pqc::Hash256> empty{};

    EXPECT_EQ(
        pqc::calculate_merkle_root(empty),
        pqc::Hash256{});
}

TEST(MerkleTest, SingleLeafIsReturnedUnchanged) {
    const std::array<pqc::Hash256, 1> leaves{make_id(0x10)};

    EXPECT_EQ(
        pqc::calculate_merkle_root(leaves),
        leaves.front());
}

TEST(MerkleTest, TwoLeavesHashTheirConcatenation) {
    const std::array leaves{
        make_id(0x00),
        make_id(0x40)
    };

    const auto expected =
        hash_pair(leaves[0], leaves[1]);

    EXPECT_EQ(
        pqc::calculate_merkle_root(leaves),
        expected);
}

TEST(MerkleTest, OddLevelDuplicatesItsLastLeaf) {
    const auto a = make_id(0x00);
    const auto b = make_id(0x40);
    const auto c = make_id(0x80);

    const std::array three_leaves{a, b, c};
    const std::array explicit_duplicate{a, b, c, c};

    const auto expected = hash_pair(
        hash_pair(a, b),
        hash_pair(c, c));

    EXPECT_EQ(
        pqc::calculate_merkle_root(three_leaves),
        expected);

    EXPECT_EQ(
        pqc::calculate_merkle_root(three_leaves),
        pqc::calculate_merkle_root(explicit_duplicate));
}

TEST(MerkleTest, FourLeavesProduceExpectedTwoLevelTree) {
    const auto a = make_id(0x00);
    const auto b = make_id(0x40);
    const auto c = make_id(0x80);
    const auto d = make_id(0xc0);

    const std::array leaves{a, b, c, d};

    const auto expected = hash_pair(
        hash_pair(a, b),
        hash_pair(c, d));

    EXPECT_EQ(
        pqc::calculate_merkle_root(leaves),
        expected);
}

TEST(MerkleTest, LeafOrderChangesTheRoot) {
    const auto a = make_id(0x20);
    const auto b = make_id(0x60);

    const std::array forward{a, b};
    const std::array reversed{b, a};

    EXPECT_NE(
        pqc::calculate_merkle_root(forward),
        pqc::calculate_merkle_root(reversed));
}

TEST(MerkleTest, ChangingOneLeafChangesTheRoot) {
    const std::array original{
        make_id(0x00),
        make_id(0x40),
        make_id(0x80)
    };

    auto changed = original;
    changed[1][7] ^= 0x01U;

    EXPECT_NE(
        pqc::calculate_merkle_root(original),
        pqc::calculate_merkle_root(changed));
}
