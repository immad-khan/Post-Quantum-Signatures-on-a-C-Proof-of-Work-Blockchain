#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace pqc {

using Byte = std::uint8_t;
using Bytes = std::vector<Byte>;
using Hash256 = std::array<Byte, 32>;

} // namespace pqc