#pragma once

#include "pqc/types.hpp"

#include <span>
#include <string>

namespace pqc {

// Computes SHA-256 over the supplied bytes.
Hash256 sha256(std::span<const Byte> data);

// Computes SHA-256(SHA-256(data)).
Hash256 sha256d(std::span<const Byte> data);

// Returns lowercase hexadecimal without a "0x" prefix.
std::string to_hex(std::span<const Byte> bytes);

} // namespace pqc