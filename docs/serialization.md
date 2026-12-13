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