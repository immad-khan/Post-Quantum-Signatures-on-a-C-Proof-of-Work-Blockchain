#include "pqc/crypto/sha256.hpp"

#include <iostream>
#include <span>
#include <string_view>

int main() {
    constexpr std::string_view message = "abc";

    const auto* data =
        reinterpret_cast<const pqc::Byte*>(message.data());

    const auto digest = pqc::sha256(
        std::span<const pqc::Byte>{data, message.size()});

    std::cout << "pqc-node: development scaffold\n";
    std::cout << "SHA-256(abc): "
              << pqc::to_hex(digest)
              << '\n';

    return 0;
}