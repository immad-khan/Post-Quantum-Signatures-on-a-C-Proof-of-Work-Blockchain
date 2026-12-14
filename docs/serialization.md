# Deterministic Serialization

## General rules

- Integers are unsigned and encoded in little-endian order.
- Fixed-width fields have no padding.
- Hashes are serialized as their raw 32-byte arrays.
- A complete decoder must reject truncated input and trailing bytes.
- C++ struct memory is never copied directly onto the wire or into storage.

## Block header, format version 1

| Field | Offset | Size | Type |
|---|---:|---:|---|
| Version | 0 | 4 bytes | uint32 |
| Previous block hash | 4 | 32 bytes | raw hash |
| Merkle root | 36 | 32 bytes | raw hash |
| Unix timestamp in seconds | 68 | 8 bytes | uint64 |
| Difficulty bits | 76 | 4 bytes | uint32 |
| Nonce | 80 | 8 bytes | uint64 |

Total size: 88 bytes.

The block ID is SHA256d of these exact 88 bytes.

Hash display currently uses the raw digest bytes converted to lowercase
hexadecimal. No display-order reversal is performed.

The difficulty-bits interpretation, proof-of-work checks, timestamp rules,
and semantic block validation are implemented separately.

## Merkle trees

Merkle leaves are transaction IDs represented as raw 32-byte hash arrays.
Leaves are not hashed again merely because they enter the tree.

For each pair of nodes, the parent is:

    SHA256d(left_hash || right_hash)

The concatenation therefore contains exactly 64 bytes.

If a level has an odd number of nodes, its final node is duplicated for the
last pair. This process repeats until one node remains.

Special cases:

- Empty input returns 32 zero bytes. This is only a placeholder and does not
  make a transactionless block valid.
- One input returns that input unchanged.

All hashes use their internal raw-byte order. No display-order reversal is
performed.

Block validation will later recompute the root from the block's transactions
and require it to equal the Merkle root in the header.

## Compact difficulty targets

The block header's `difficulty_bits` field uses a compact target encoding.

Given `bits`:

    exponent = bits >> 24
    coefficient = bits & 0x007fffff

The sign bit `0x00800000` is reserved and must be zero.

If exponent <= 3:

    target = coefficient >> (8 * (3 - exponent))

Otherwise:

    target = coefficient << (8 * (exponent - 3))

A compact target is invalid if:

- Its sign bit is set.
- Its coefficient is zero.
- Its decoded target is zero.
- Its decoded target requires more than 256 bits.

For example, `0x1d00ffff` decodes to the 32-byte big-endian value:

    00000000ffff0000000000000000000000000000000000000000000000000000

The raw SHA256d digest bytes are interpreted as one unsigned 256-bit
big-endian integer. Proof of work is valid when:

    header_hash <= decoded_target

This is a project-specific protocol decision; no Bitcoin display-order or
network compatibility is claimed.

The value `0x2000ffff` is used only as an easy test difficulty. It requires
approximately 8 bits of work and is not a final chain-security parameter.

Mining starts at the header's supplied nonce and hashes at most the requested
number of candidates. Difficulty adjustment and accumulated-work fork choice
are separate later components.

## Demonstration chain parameters

The initial local demonstration chain uses:

- Chain ID: SHA-256 of `pqc-blockchain-lab:demo:v1`
- Target block interval: 10 seconds
- Difficulty adjustment interval: 20 blocks
- Maximum block size: 1,000,000 bytes
- Initial test difficulty: `0x2000ffff`
- Initial subsidy: 5,000,000,000 base units
- Halving interval: 10,000 blocks
- Coinbase maturity: 10 blocks

The initial difficulty is intentionally easy for development and tests.

No genesis block is defined yet. Genesis will be added after coinbase and
regular transactions can be serialized and committed through a Merkle root.
The current node executable is only a deterministic header-mining demo.

## Transactions

### Signature scheme identifiers

| Scheme | Serialized value |
|---|---:|
| secp256k1 | 1 |
| ML-DSA-44 | 2 |
| Falcon-512 | 3 |
| SLH-DSA-SHA2-128s | 4 |
| Hybrid secp256k1 + ML-DSA-44 | 5 |

Unknown scheme identifiers may be structurally decoded but must be rejected
during semantic validation.

### Full transaction encoding

All integers are little-endian.

| Field | Encoding |
|---|---|
| Version | uint32 |
| Scheme identifier | uint8 |
| Input count | uint32 |
| Inputs | See below |
| Output count | uint32 |
| Outputs | See below |
| Lock time | uint32 |

Each input contains:

| Field | Encoding |
|---|---|
| Previous transaction ID | 32 raw bytes |
| Previous output index | uint32 |
| Public-key length | uint32 |
| Public key | Raw bytes |
| Signature length | uint32 |
| Signature | Raw bytes |

Each output contains:

| Field | Encoding |
|---|---|
| Value in base units | uint64 |
| Address, currently a public-key hash | 32 raw bytes |

### Transaction IDs

The transaction ID is SHA256d of the transaction encoding with every
signature-length field and signature byte sequence omitted.

Public keys, outpoints, outputs, values, lock time, version, and scheme ID
remain committed by the transaction ID.

Structural decoding does not prove that a transaction is valid. Signature
verification, coinbase rules, value checks, UTXO checks, size limits, and
double-spend prevention are separate validation steps.

## Blocks

A block is encoded as:

| Field | Encoding |
|---|---|
| Block header | Exactly 88 bytes |
| Transaction count | uint32 little-endian |
| Transactions | Full transaction encodings, concatenated in order |

Transactions have no additional length prefix because their counts and
length-delimited fields make them self-delimiting.

The block ID is the block header hash: SHA256d of the 88-byte header.

The header's Merkle root is calculated from the transaction IDs in their
serialized block order. Full transaction signatures do not directly affect
transaction IDs under the current transaction-ID rule.

Block decoding is structural only. It does not establish proof-of-work
validity, transaction validity, coinbase correctness, or chain validity.

An empty transaction list can be structurally decoded for parser testing.
Semantic block validation will reject an empty block later.

## Transactions

### Signature scheme identifiers

| Scheme | Serialized value |
|---|---:|
| secp256k1 | 1 |
| ML-DSA-44 | 2 |
| Falcon-512 | 3 |
| SLH-DSA-SHA2-128s | 4 |
| Hybrid secp256k1 + ML-DSA-44 | 5 |

Unknown scheme identifiers may be structurally decoded but must be rejected
during semantic validation.

### Full transaction encoding

All integers are little-endian.

| Field | Encoding |
|---|---|
| Version | uint32 |
| Scheme identifier | uint8 |
| Input count | uint32 |
| Inputs | See below |
| Output count | uint32 |
| Outputs | See below |
| Lock time | uint32 |

Each input contains:

| Field | Encoding |
|---|---|
| Previous transaction ID | 32 raw bytes |
| Previous output index | uint32 |
| Public-key length | uint32 |
| Public key | Raw bytes |
| Signature length | uint32 |
| Signature | Raw bytes |

Each output contains:

| Field | Encoding |
|---|---|
| Value in base units | uint64 |
| Address, currently a public-key hash | 32 raw bytes |

### Transaction IDs

The transaction ID is SHA256d of the transaction encoding with every
signature-length field and signature byte sequence omitted.

Public keys, outpoints, outputs, values, lock time, version, and scheme ID
remain committed by the transaction ID.

Structural decoding does not prove that a transaction is valid. Signature
verification, coinbase rules, value checks, UTXO checks, size limits, and
double-spend prevention are separate validation steps.

## Coinbase transactions

A coinbase transaction currently has:

- Version 1
- One input
- A previous transaction ID consisting of 32 zero bytes
- Previous output index `0xffffffff`
- Public-key field contains a 12-byte height commitment:

      "PQCB" || uint64_little_endian(block_height)

- Empty signature field
- One or more outputs
- Lock time 0

The null previous output identifies a coinbase structurally. Full block
validation will later enforce that the first transaction is the only
coinbase and that its subsidy and fees are correct.

Genesis uses height zero. Every subsequent block must commit to its actual
height. This gives otherwise identical coinbase transactions different
transaction IDs.

## Genesis block

Genesis format version 1 uses:

- Header version 1
- Previous block hash: 32 zero bytes
- Timestamp: 1,700,000,000 Unix seconds
- Initial difficulty from the demonstration chain parameters
- One coinbase transaction
- Coinbase value: the initial block subsidy
- Merkle root: the coinbase transaction ID
- Nonce: found by deterministic mining starting at zero

The genesis destination is:

    SHA-256("pqc-blockchain-lab:genesis-destination:v1")

This is a deterministic demonstration destination, not a wallet address with
a currently available private key. Wallet-controlled mining destinations
will be implemented later.

Genesis mining uses the easy development difficulty. It demonstrates block
construction and proof of work, not production chain security.

# In-Memory Active Chain

The blockchain starts with the deterministic demonstration genesis block at
height zero. Blocks are stored in memory in active-chain order.

The current block-connection checks are:

1. Header version is 1.
2. The block contains at least one transaction.
3. The first transaction has the structural coinbase form.
4. No later transaction has the structural coinbase form.
5. The transaction IDs reproduce the header's Merkle root.
6. The header has valid proof of work.
7. The previous-block hash identifies the current active-chain tip.
8. The child uses the same difficulty as its parent.
9. The coinbase output total is at most the height-dependent subsidy plus
   the actual fees supplied by the block's regular transactions.
10. The serialized block size does not exceed the configured limit.
11. The block timestamp is strictly greater than the median timestamp of up
    to the previous 11 active-chain blocks.
12. The block timestamp is no more than 7,200 seconds ahead of the supplied
    validation time. Equality with this future limit is accepted.

Difficulty is temporarily fixed. Retargeting will replace this rule later.

A failed connection does not modify the active chain.

The current checks are deliberately incomplete. They do not yet establish
transaction validity. In particular, signatures, UTXO existence, double
spends, input/output values, and maturity are not validated by this component.

## Timestamp validation

For fewer than 11 previous blocks, all available active-chain blocks are
used. For an even number of timestamps, the upper middle value is selected.

Genesis is constructed deterministically and is not compared against the
node's current wall clock. Subsequent blocks use the median-time and
future-time rules above.

Tests supply an explicit validation time. The normal node-facing overload
uses the system clock.

Forks, reorganizations, accumulated-work comparison, networking, and disk
persistence are also later milestones. Restarting the executable currently
recreates the demonstration chain from genesis.
