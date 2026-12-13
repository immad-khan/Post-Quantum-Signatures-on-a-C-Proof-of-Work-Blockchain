#include "pqc/merkle.hpp"

#include "pqc/crypto/sha256.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>
#include <vector>

namespace pqc {
namespace {

Hash256 hash_pair(const Hash256& left, const Hash256& right) {
    std::array<Byte, 64> combined{};

    std::copy(
        left.begin(),
        left.end(),
        combined.begin());

    std::copy(
        right.begin(),
        right.end(),
        combined.begin() + left.size());

    return sha256d(combined);
}

} // namespace

Hash256 calculate_merkle_root(std::span<const Hash256> leaves) {
    if (leaves.empty()) {
        return Hash256{};
    }

    std::vector<Hash256> level(leaves.begin(), leaves.end());

    while (level.size() > 1) {
        std::vector<Hash256> next_level;
        next_level.reserve((level.size() + 1) / 2);

        for (std::size_t i = 0; i < level.size(); i += 2) {
            const auto& left = level[i];

            // Duplicate the final node when the level has odd length.
            const auto& right =
                (i + 1 < level.size()) ? level[i + 1] : level[i];

            next_level.push_back(hash_pair(left, right));
        }

        level = std::move(next_level);
    }

    return level.front();
}

} // namespace pqc