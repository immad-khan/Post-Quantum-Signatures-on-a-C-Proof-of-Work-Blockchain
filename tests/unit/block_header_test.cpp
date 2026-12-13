#include "pqc/block_header.hpp"

#include "pqc/crypto/sha256.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <stdexcept>
#include <string>

namespace {

pqc::BlockHeader make_header() {
    pqc::BlockHeader header;

    header.version = 0x01020304U;

    for (std::size_t i = 0; i < header.previous_hash.size(); ++i) {
        header.previous_hash[i] =
            static_cast<pqc::Byte>(i);

        header.merkle_root[i] =
            static_cast<pqc::Byte>(0xffU - i);
    }

    header.timestamp = 0x0102030405060708ULL;
    header.difficulty_bits = 0x1d00ffffU;
    header.nonce = 0xf1e2d3c4b5a69788ULL;

    return header;
}

} // namespace

TEST(BlockHeaderTest, ExactEncodingIsStable) {
    pqc::BlockHeader header;

    header.version = 1;
    header.timestamp = 2;
    header.difficulty_bits = 3;
    header.nonce = 4;

    const auto encoded = header.serialize();

    ASSERT_EQ(encoded.size(), pqc::BlockHeader::kSerializedSize);
    ASSERT_EQ(encoded.size(), 88U);

    // 4-byte version, two zero hashes, 8-byte timestamp,
    // 4-byte difficulty bits, and 8-byte nonce.
    const std::string expected =
        std::string("01000000") +
        std::string(128, '0') +
        "0200000000000000"
        "03000000"
        "0400000000000000";

    EXPECT_EQ(pqc::to_hex(encoded), expected);
}

TEST(BlockHeaderTest, RoundTripPreservesEveryField) {
    const auto original = make_header();
    const auto encoded = original.serialize();

    const auto decoded =
        pqc::BlockHeader::deserialize(encoded);

    EXPECT_EQ(decoded, original);
    EXPECT_EQ(decoded.serialize(), encoded);
}

TEST(BlockHeaderTest, EveryTruncatedEncodingIsRejected) {
    const auto encoded = make_header().serialize();

    for (std::size_t length = 0;
         length < encoded.size();
         ++length) {
        SCOPED_TRACE(length);

        const pqc::Bytes truncated(
            encoded.begin(),
            encoded.begin() + length);

        EXPECT_THROW(
            static_cast<void>(pqc::BlockHeader::deserialize(truncated)),
            std::out_of_range);
    }
}

TEST(BlockHeaderTest, TrailingBytesAreRejected) {
    auto encoded = make_header().serialize();
    encoded.push_back(0x00);

    EXPECT_THROW(
        static_cast<void>(pqc::BlockHeader::deserialize(encoded)),
        std::invalid_argument);
}

TEST(BlockHeaderTest, HashIsDoubleSha256OfSerializedHeader) {
    const auto header = make_header();
    const auto encoded = header.serialize();

    EXPECT_EQ(header.hash(), pqc::sha256d(encoded));
}

TEST(BlockHeaderTest, ChangingAnyFieldChangesTheHash) {
    const auto original = make_header();
    const auto original_hash = original.hash();

    auto changed = original;
    ++changed.version;
    EXPECT_NE(changed.hash(), original_hash);

    changed = original;
    changed.previous_hash[0] ^= 0x01U;
    EXPECT_NE(changed.hash(), original_hash);

    changed = original;
    changed.merkle_root[31] ^= 0x80U;
    EXPECT_NE(changed.hash(), original_hash);

    changed = original;
    ++changed.timestamp;
    EXPECT_NE(changed.hash(), original_hash);

    changed = original;
    ++changed.difficulty_bits;
    EXPECT_NE(changed.hash(), original_hash);

    changed = original;
    ++changed.nonce;
    EXPECT_NE(changed.hash(), original_hash);
}
