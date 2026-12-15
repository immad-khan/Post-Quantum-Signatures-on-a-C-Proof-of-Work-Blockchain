#pragma once

#include "pqc/types.hpp"

#include <span>

namespace pqc {

// Returns false if the operating-system CSPRNG fails.
bool fill_random_bytes(std::span<Byte> output) noexcept;

} // namespace pqc