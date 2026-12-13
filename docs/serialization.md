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