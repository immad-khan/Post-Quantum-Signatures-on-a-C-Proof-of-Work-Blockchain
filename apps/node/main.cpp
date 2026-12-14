#include "pqc/blockchain.hpp"
#include "pqc/crypto/sha256.hpp"
#include "pqc/genesis.hpp"
#include "pqc/pow.hpp"

#include <cstdint>
#include <exception>
#include <iostream>
#include <stdexcept>

namespace {

pqc::Block mine_child(const pqc::Blockchain& chain) {
    pqc::Block block;
    const auto& parent = chain.tip();
    const auto& parameters = chain.parameters();

    block.header.version = 1;
    block.header.previous_hash = parent.hash();
    block.header.timestamp =
        parent.header.timestamp +
        parameters.target_block_time_seconds;
    block.header.difficulty_bits =
        parent.header.difficulty_bits;

    block.transactions.push_back(
        pqc::make_coinbase_transaction(
            parameters.initial_block_subsidy,
            pqc::genesis_destination(),
            static_cast<std::uint64_t>(chain.height() + 1)));

    block.header.merkle_root = block.computed_merkle_root();

    const auto mined = pqc::mine_block_header(
        block.header,
        1'000'000);

    if (!mined) {
        throw std::runtime_error("Child-block mining failed");
    }

    block.header = *mined;
    return block;
}

} // namespace

int main() {
    try {
        pqc::Blockchain chain;

        std::cout << "PQC Blockchain Lab\n";
        std::cout << "Genesis height: " << chain.height() << '\n';
        std::cout << "Genesis hash: "
                  << pqc::to_hex(chain.tip().hash()) << "\n\n";

        std::cout << "Mining a child block...\n";

        const auto child = mine_child(chain);
        const auto result = chain.connect_block(child);

        if (result != pqc::BlockError::kNone) {
            std::cerr << "Block rejected: "
                      << pqc::block_error_message(result) << '\n';
            return 2;
        }

        std::cout << "Block connected successfully\n";
        std::cout << "Current height: " << chain.height() << '\n';
        std::cout << "Current tip: "
                  << pqc::to_hex(chain.tip().hash()) << '\n';
        std::cout << "Tip nonce: "
                  << chain.tip().header.nonce << '\n';
        std::cout << "UTXO entries: "
                  << chain.utxo_size() << '\n';

        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Node demonstration failed: "
                  << error.what() << '\n';
        return 1;
    }
}
