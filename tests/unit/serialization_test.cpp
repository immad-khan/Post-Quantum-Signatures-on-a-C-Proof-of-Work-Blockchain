#include "pqc/serialization.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>

TEST(SerializationTest, FixedWidthIntegersUseLittleEndian) {
    pqc::ByteWriter writer;

    writer.write_u8(0xab);
    writer.write_u16_le(0x1234);
    writer.write_u32_le(0x12345678U);
    writer.write_u64_le(0x0102030405060708ULL);

    const pqc::Bytes expected{
        0xab,
        0x34, 0x12,
        0x78, 0x56, 0x34, 0x12,
        0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01
    };

    EXPECT_EQ(writer.bytes(), expected);
}

TEST(SerializationTest, ValuesRoundTrip) {
    pqc::ByteWriter writer;

    writer.write_u8(0x7f);
    writer.write_u16_le(0x1234);
    writer.write_u32_le(0x89abcdefU);
    writer.write_u64_le(0x0123456789abcdefULL);

    const pqc::Bytes payload{0xde, 0xad, 0xbe, 0xef};
    writer.write_bytes(payload);

    pqc::ByteReader reader{writer.bytes()};

    EXPECT_EQ(reader.read_u8(), 0x7f);
    EXPECT_EQ(reader.read_u16_le(), 0x1234);
    EXPECT_EQ(reader.read_u32_le(), 0x89abcdefU);
    EXPECT_EQ(reader.read_u64_le(), 0x0123456789abcdefULL);

    const auto decoded_payload = reader.read_bytes(payload.size());
    const pqc::Bytes decoded_bytes{
        decoded_payload.begin(),
        decoded_payload.end()
    };

    EXPECT_EQ(decoded_bytes, payload);
    EXPECT_EQ(reader.remaining(), 0U);
    EXPECT_NO_THROW(reader.require_empty());
}

TEST(SerializationTest, TruncatedIntegerIsRejected) {
    // A uint32 needs four bytes, but only three are supplied.
    const pqc::Bytes input{0x78, 0x56, 0x34};
    pqc::ByteReader reader{input};

    EXPECT_THROW(reader.read_u32_le(), std::out_of_range);

    // The failed read must not consume any input.
    EXPECT_EQ(reader.remaining(), 3U);
}

TEST(SerializationTest, TrailingBytesAreRejected) {
    const pqc::Bytes input{0x2a, 0xff};
    pqc::ByteReader reader{input};

    EXPECT_EQ(reader.read_u8(), 0x2a);
    EXPECT_EQ(reader.remaining(), 1U);
    EXPECT_THROW(reader.require_empty(), std::invalid_argument);

    EXPECT_EQ(reader.read_u8(), 0xff);
    EXPECT_NO_THROW(reader.require_empty());
}

TEST(SerializationTest, OutOfBoundsByteReadIsRejected) {
    const pqc::Bytes input{0x10, 0x20};
    pqc::ByteReader reader{input};

    EXPECT_THROW(reader.read_bytes(3), std::out_of_range);
    EXPECT_EQ(reader.remaining(), 2U);

    const auto remaining_bytes = reader.read_bytes(2);
    EXPECT_EQ(remaining_bytes.size(), 2U);
    EXPECT_EQ(reader.remaining(), 0U);
}