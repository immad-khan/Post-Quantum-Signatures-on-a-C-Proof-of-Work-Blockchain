#pragma once

#include "pqc/types.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace pqc {

// Builds a deterministic byte sequence.
class ByteWriter {
public:
    void write_u8(Byte value);
    void write_u16_le(std::uint16_t value);
    void write_u32_le(std::uint32_t value);
    void write_u64_le(std::uint64_t value);

    void write_bytes(std::span<const Byte> input);

    [[nodiscard]] const Bytes& bytes() const noexcept;

private:
    Bytes buffer_;
};

// Reads a deterministic byte sequence with bounds checking.
// The input must remain alive while the reader is being used.
class ByteReader {
public:
    explicit ByteReader(std::span<const Byte> input) noexcept;

    Byte read_u8();
    std::uint16_t read_u16_le();
    std::uint32_t read_u32_le();
    std::uint64_t read_u64_le();

    // Returns a view into the original input.
    std::span<const Byte> read_bytes(std::size_t count);

    [[nodiscard]] std::size_t remaining() const noexcept;

    // Higher-level decoders call this after reading a complete object.
    // It rejects unexpected trailing bytes.
    void require_empty() const;

private:
    std::span<const Byte> input_;
    std::size_t offset_ = 0;
};

} // namespace pqc