#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace pqc {

using Byte = std::uint8_t;
using Hash256 = std::array<Byte, 32>;

// Computes SHA-256 over the supplied bytes.
Hash256 sha256(std::span<const Byte> data);

// Computes SHA-256(SHA-256(data)).
Hash256 sha256d(std::span<const Byte> data);

// Returns lowercase hexadecimal without a "0x" prefix.
std::string to_hex(std::span<const Byte> bytes);

} // namespace pqc