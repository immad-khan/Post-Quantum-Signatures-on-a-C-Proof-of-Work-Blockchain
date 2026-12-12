
### 3.8 Record the scope decision

Create `docs/decisions.md`:

```markdown
# Project Decisions

## D001: Remove Hyperledger Fabric from the core scope

Status: Accepted

The project will implement one C++ proof-of-work blockchain. Fabric, Go
chaincode, the Fabric gateway, and dual-chain comparisons are removed.

Reason: the remaining chain, signature schemes, networking, store,
benchmarks, and paper already form a substantial single-developer project.
A permissioned-ledger comparison can be future work.

## D002: Compare signature schemes on one chain

Status: Accepted

Each benchmark run will use a fresh chain with one signature scheme fixed in
the genesis configuration. All schemes will use the same workload, chain
parameters, and hardware.

## D003: Do not implement cryptographic primitives manually

Status: Accepted

OpenSSL will provide hashing and general cryptographic utilities.
libsecp256k1 will provide secp256k1. liboqs will provide the post-quantum
schemes. Versions will be recorded before their integration.

## D004: Security claim

Status: Accepted

The result is a post-quantum signature layer, not a fully quantum-proof
blockchain. Mining, peer transport, side channels, and production security
are outside that claim.