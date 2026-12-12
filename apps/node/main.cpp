#include "pqc/chain_params.hpp"
#include "pqc/crypto/sha256.hpp"
#include "pqc/genesis.hpp"
#include "pqc/pow.hpp"

#include <exception>
#include <iostream>

int main() {
    try {
        const auto parameters = pqc::demo_chain_parameters();
        const auto genesis = pqc::create_genesis_block(parameters);

        const auto& coinbase = genesis.transactions.front();
        const auto encoded = genesis.serialize();
        const auto decoded = pqc::Block::deserialize(encoded);

        const bool pow_valid =
            pqc::has_valid_proof_of_work(genesis.header);

        const bool merkle_valid =
            genesis.has_valid_merkle_root();

        const bool round_trip_valid = decoded == genesis;

        std::cout << "PQC Blockchain Lab\n";
        std::cout << "Deterministic genesis block\n\n";

        std::cout << "Block hash: "
                  << pqc::to_hex(genesis.hash()) << '\n';
        std::cout << "Nonce: "
                  << genesis.header.nonce << '\n';
        std::cout << "Transactions: "
                  << genesis.transactions.size() << '\n';
        std::cout << "Coinbase transaction ID: "
                  << pqc::to_hex(coinbase.id()) << '\n';
        std::cout << "Coinbase value (base units): "
                  << coinbase.outputs.front().value << '\n';
        std::cout << "Serialized block size: "
                  << encoded.size() << " bytes\n";
        std::cout << "Merkle root valid: "
                  << (merkle_valid ? "true" : "false") << '\n';
        std::cout << "Proof of work valid: "
                  << (pow_valid ? "true" : "false") << '\n';
        std::cout << "Serialization round trip valid: "
                  << (round_trip_valid ? "true" : "false") << '\n';

        return pow_valid && merkle_valid && round_trip_valid ? 0 : 2;
    } catch (const std::exception& error) {
        std::cerr << "Genesis creation failed: "
                  << error.what() << '\n';
        return 1;
    }
}