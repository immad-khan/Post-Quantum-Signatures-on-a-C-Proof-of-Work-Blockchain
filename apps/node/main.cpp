#include "pqc/block_header.hpp"
#include "pqc/chain_params.hpp"
#include "pqc/crypto/sha256.hpp"
#include "pqc/pow.hpp"

#include <cstdint>
#include <iostream>
using namespace std;
int main() {
    const auto parameters = pqc::demo_chain_parameters();

    pqc::BlockHeader header;

    header.version = 1;
    header.previous_hash.fill(0x00);

    // Arbitrary commitment for this header-only demonstration.
    // This is not a genesis block or a real transaction Merkle root.
    header.merkle_root = parameters.chain_id;

    header.timestamp = 1'700'000'000;
    header.difficulty_bits = parameters.initial_difficulty_bits;
    header.nonce = 0;

    constexpr std::uint64_t max_attempts = 1'000'000;

    std::cout << "PQC Blockchain Lab\n";
    std::cout << "Header-only mining demonstration\n";
    std::cout << "Mining...\n";

    const auto mined =
        pqc::mine_block_header(header, max_attempts);

    if (!mined) {
        std::cerr << "No valid proof of work found within "
                  << max_attempts << " attempts.\n";
        return 1;
    }

    const bool valid = pqc::has_valid_proof_of_work(*mined);

    std::cout << "Nonce: " << mined->nonce << '\n';
    std::cout << "Header hash: "
              << pqc::to_hex(mined->hash()) << '\n';
    std::cout << "Proof of work valid: "
              << (valid ? "true" : "false") << '\n';

    return valid ? 0 : 2;
}