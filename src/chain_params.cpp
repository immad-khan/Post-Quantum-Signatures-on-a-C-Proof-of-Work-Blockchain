#include "pqc/chain_params.hpp"

#include "pqc/crypto/sha256.hpp"

#include <span>
#include <string_view>

namespace pqc {

ChainParameters demo_chain_parameters() {
    ChainParameters parameters;

    constexpr std::string_view chain_id_text =
        "pqc-blockchain-lab:demo:v1";

    const auto* data =
        reinterpret_cast<const Byte*>(chain_id_text.data());

    parameters.chain_id = sha256(
        std::span<const Byte>{data, chain_id_text.size()});

    return parameters;
}

} // namespace pqc