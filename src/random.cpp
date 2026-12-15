#include "pqc/random.hpp"

#include <openssl/rand.h>

#include <limits>

namespace pqc {

bool fill_random_bytes(std::span<Byte> output) noexcept {
    if (output.empty()) {
        return true;
    }

    if (output.size() >
        static_cast<std::size_t>(
            std::numeric_limits<int>::max())) {
        return false;
    }

    return RAND_bytes(
               output.data(),
               static_cast<int>(output.size())) == 1;
}

} // namespace pqc