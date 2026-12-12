# PQC Blockchain Lab

An educational C++20 proof-of-work blockchain for measuring the cost of
classical and post-quantum transaction signatures.

The project will include a UTXO blockchain, wallet, P2P networking,
persistent storage, JSON-RPC, an e-commerce demonstrator, and reproducible
benchmarks.

The coin has no monetary value. This prototype is not production software.

## Current scope

One C++ blockchain is implemented. Hyperledger Fabric has been removed from
the core project and may be discussed as future work.

Planned signature schemes:

- secp256k1
- ML-DSA-44
- Falcon-512
- SLH-DSA-SHA2-128s

The project provides a post-quantum signature layer, not a fully
quantum-proof system.

## Current development status

The repository currently contains the initial build scaffold, OpenSSL
SHA-256/SHA256d support, and unit tests. Blockchain mining and transactions
are not implemented yet.

## Build and test

Requirements:

- Ubuntu 22.04 or 24.04
- A C++20 compiler
- CMake 3.22 or newer
- Ninja
- OpenSSL 3 development files

```bash
sudo apt install build-essential cmake ninja-build git libssl-dev

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/pqc_node