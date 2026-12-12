#include "pqc/crypto/sha256.hpp"

#include <openssl/evp.h>

#include <memory>
#include <stdexcept>

namespace pqc {

Hash256 sha256(std::span<const Byte> data) {
    Hash256 digest{};
    unsigned int digest_length = 0;

    using Context = std::unique_ptr<
        EVP_MD_CTX,
        decltype(&EVP_MD_CTX_free)>;

    Context context{EVP_MD_CTX_new(), &EVP_MD_CTX_free};

    if (!context) {
        throw std::runtime_error("Failed to allocate OpenSSL digest context");
    }

    if (EVP_DigestInit_ex(
            context.get(),
            EVP_sha256(),
            nullptr) != 1) {
        throw std::runtime_error("Failed to initialize SHA-256");
    }

    if (!data.empty() &&
        EVP_DigestUpdate(
            context.get(),
            data.data(),
            data.size()) != 1) {
        throw std::runtime_error("Failed to update SHA-256");
    }

    if (EVP_DigestFinal_ex(
            context.get(),
            digest.data(),
            &digest_length) != 1) {
        throw std::runtime_error("Failed to finalize SHA-256");
    }

    if (digest_length != digest.size()) {
        throw std::runtime_error("Unexpected SHA-256 digest length");
    }

    return digest;
}

Hash256 sha256d(std::span<const Byte> data) {
    const auto first_hash = sha256(data);
    return sha256(first_hash);
}

std::string to_hex(std::span<const Byte> bytes) {
    static constexpr char hex_digits[] = "0123456789abcdef";

    std::string result;
    result.resize(bytes.size() * 2);

    for (std::size_t i = 0; i < bytes.size(); ++i) {
        const auto high =
            static_cast<std::size_t>(bytes[i] >> 4U);
        const auto low =
            static_cast<std::size_t>(bytes[i] & 0x0FU);

        result[2 * i] = hex_digits[high];
        result[2 * i + 1] = hex_digits[low];
    }

    return result;
}

} // namespace pqc