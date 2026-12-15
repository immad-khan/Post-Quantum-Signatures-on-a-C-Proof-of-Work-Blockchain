#include "pqc/signature.hpp"

#include <secp256k1.h>

#include <array>
#include <stdexcept>
#include <vector>

namespace pqc {
namespace {

secp256k1_context* signing_context() {
    static secp256k1_context* context =
        secp256k1_context_create(SECP256K1_CONTEXT_SIGN);

    if (!context) {
        throw std::runtime_error(
            "Failed to create secp256k1 signing context");
    }

    return context;
}

secp256k1_context* verification_context() {
    static secp256k1_context* context =
        secp256k1_context_create(SECP256K1_CONTEXT_VERIFY);

    return context;
}

} // namespace

class Secp256k1Scheme final : public SignatureScheme {
public:
    SchemeId id() const noexcept override {
        return SchemeId::kSecp256k1;
    }

    KeyPair generate() const override {
        KeyPair pair;
        pair.secret_key.resize(32);

        // OS randomness through libsecp256k1's randomization is not a
        // key-generation API, so use OpenSSL for secret generation.
        // The wallet will later encrypt this material at rest.
        extern bool fill_random_bytes(std::span<Byte>);

        for (int attempts = 0; attempts < 128; ++attempts) {
            if (!fill_random_bytes(pair.secret_key)) {
                throw std::runtime_error(
                    "Operating-system randomness failed");
            }

            if (secp256k1_ec_seckey_verify(
                    signing_context(),
                    pair.secret_key.data()) == 1) {
                break;
            }

            if (attempts == 127) {
                throw std::runtime_error(
                    "Unable to generate a valid secp256k1 secret key");
            }
        }

        secp256k1_pubkey public_key{};

        if (secp256k1_ec_pubkey_create(
                signing_context(),
                &public_key,
                pair.secret_key.data()) != 1) {
            throw std::runtime_error(
                "Failed to derive secp256k1 public key");
        }

        pair.public_key.resize(33);
        std::size_t output_length = pair.public_key.size();

        if (secp256k1_ec_pubkey_serialize(
                signing_context(),
                pair.public_key.data(),
                &output_length,
                &public_key,
                SECP256K1_EC_COMPRESSED) != 1 ||
            output_length != 33) {
            throw std::runtime_error(
                "Failed to serialize secp256k1 public key");
        }

        return pair;
    }

    Bytes sign(
        std::span<const Byte> secret_key,
        const Hash256& message) const override {

        if (secret_key.size() != 32) {
            throw std::invalid_argument(
                "secp256k1 secret key must contain 32 bytes");
        }

        secp256k1_ecdsa_signature signature{};

        if (secp256k1_ecdsa_sign(
                signing_context(),
                &signature,
                message.data(),
                secret_key.data(),
                nullptr,
                nullptr) != 1) {
            throw std::invalid_argument(
                "Invalid secp256k1 signing key");
        }

        Bytes der(72);
        std::size_t der_length = der.size();

        if (secp256k1_ecdsa_signature_serialize_der(
                signing_context(),
                der.data(),
                &der_length,
                &signature) != 1) {
            throw std::runtime_error(
                "Failed to serialize secp256k1 signature");
        }

        der.resize(der_length);
        return der;
    }

    bool verify(
        std::span<const Byte> public_key_bytes,
        const Hash256& message,
        std::span<const Byte> signature_bytes)
        const noexcept override {

        auto* context = verification_context();

        if (!context) {
            return false;
        }

        secp256k1_pubkey public_key{};

        if (secp256k1_ec_pubkey_parse(
                context,
                &public_key,
                public_key_bytes.data(),
                public_key_bytes.size()) != 1) {
            return false;
        }

        secp256k1_ecdsa_signature signature{};

        // Strict DER parsing: malformed or non-der signatures are rejected.
        if (secp256k1_ecdsa_signature_parse_der(
                context,
                &signature,
                signature_bytes.data(),
                signature_bytes.size()) != 1) {
            return false;
        }

        // libsecp256k1 rejects high-S values during verification.
        return secp256k1_ecdsa_verify(
                   context,
                   &signature,
                   message.data(),
                   &public_key) == 1;
    }
};

std::unique_ptr<SignatureScheme> make_secp256k1_scheme() {
    return std::make_unique<Secp256k1Scheme>();
}

std::unique_ptr<SignatureScheme> make_signature_scheme(
    SchemeId scheme) {
    if (scheme == SchemeId::kSecp256k1) {
        return make_secp256k1_scheme();
    }

    return nullptr;
}

} // namespace pqc