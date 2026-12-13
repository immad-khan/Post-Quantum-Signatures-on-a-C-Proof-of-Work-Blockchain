#include "pqc/crypto/sha256.hpp"

#include <gtest/gtest.h>

#include <span>
#include <string_view>

namespace {

pqc::Hash256 hash_text(std::string_view text) {
    const auto* data =
        reinterpret_cast<const pqc::Byte*>(text.data());

    return pqc::sha256(
        std::span<const pqc::Byte>{data, text.size()});
}

} // namespace

TEST(Sha256Test, EmptyInputMatchesKnownVector) {
    const auto digest = hash_text("");

    EXPECT_EQ(
        pqc::to_hex(digest),
        "e3b0c44298fc1c149afbf4c8996fb924"
        "27ae41e4649b934ca495991b7852b855");
}

TEST(Sha256Test, AbcMatchesKnownVector) {
    const auto digest = hash_text("abc");

    EXPECT_EQ(
        pqc::to_hex(digest),
        "ba7816bf8f01cfea414140de5dae2223"
        "b00361a396177a9cb410ff61f20015ad");
}

TEST(Sha256Test, DoubleHashOfEmptyInputMatchesKnownVector) {
    const auto digest =
        pqc::sha256d(std::span<const pqc::Byte>{});

    EXPECT_EQ(
        pqc::to_hex(digest),
        "5df6e0e2761359d30a8275058e299fcc"
        "0381534545f55cf43e41983f5d4c9456");
}