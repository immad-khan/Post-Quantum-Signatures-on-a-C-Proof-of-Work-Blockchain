#include "pqc/serialization.hpp"

#include <stdexcept>
#include <string>
#include <type_traits>

namespace pqc {
namespace {

template <typename T>
void append_little_endian(Bytes& output, T value) {
    static_assert(std::is_unsigned_v<T>);

    for (std::size_t i = 0; i < sizeof(T); ++i) {
        output.push_back(
            static_cast<Byte>(value & static_cast<T>(0xffU)));

        value = static_cast<T>(value >> 8U);
    }
}

template <typename T>
T decode_little_endian(std::span<const Byte> input) {
    static_assert(std::is_unsigned_v<T>);

    T value = 0;

    for (std::size_t i = 0; i < sizeof(T); ++i) {
        const auto shifted =
            static_cast<T>(input[i]) << (8U * i);

        value = static_cast<T>(value | shifted);
    }

    return value;
}

} // namespace

void ByteWriter::write_u8(Byte value) {
    buffer_.push_back(value);
}

void ByteWriter::write_u16_le(std::uint16_t value) {
    append_little_endian(buffer_, value);
}

void ByteWriter::write_u32_le(std::uint32_t value) {
    append_little_endian(buffer_, value);
}

void ByteWriter::write_u64_le(std::uint64_t value) {
    append_little_endian(buffer_, value);
}

void ByteWriter::write_bytes(std::span<const Byte> input) {
    buffer_.insert(buffer_.end(), input.begin(), input.end());
}

const Bytes& ByteWriter::bytes() const noexcept {
    return buffer_;
}

ByteReader::ByteReader(std::span<const Byte> input) noexcept
    : input_(input) {}

Byte ByteReader::read_u8() {
    return read_bytes(1)[0];
}

std::uint16_t ByteReader::read_u16_le() {
    return decode_little_endian<std::uint16_t>(
        read_bytes(sizeof(std::uint16_t)));
}

std::uint32_t ByteReader::read_u32_le() {
    return decode_little_endian<std::uint32_t>(
        read_bytes(sizeof(std::uint32_t)));
}

std::uint64_t ByteReader::read_u64_le() {
    return decode_little_endian<std::uint64_t>(
        read_bytes(sizeof(std::uint64_t)));
}

std::span<const Byte> ByteReader::read_bytes(std::size_t count) {
    // Check before advancing. A failed read leaves the reader unchanged.
    if (count > input_.size() - offset_) {
        throw std::out_of_range(
            "ByteReader: attempted to read past the end of the input");
    }

    const auto result = input_.subspan(offset_, count);
    offset_ += count;
    return result;
}

std::size_t ByteReader::remaining() const noexcept {
    return input_.size() - offset_;
}

void ByteReader::require_empty() const {
    if (remaining() != 0) {
        throw std::invalid_argument(
            "ByteReader: " +
            std::to_string(remaining()) +
            " unexpected trailing byte(s)");
    }
}

} // namespace pqc