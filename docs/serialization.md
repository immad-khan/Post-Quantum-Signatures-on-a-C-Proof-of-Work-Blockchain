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