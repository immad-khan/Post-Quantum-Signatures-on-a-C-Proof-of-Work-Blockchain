# In-Memory Wallet

The initial wallet supports secp256k1 keys and in-memory operation only.
Closing the process discards its keys. Persistent encrypted key storage and
the command-line interface are separate milestones.

An address is SHA-256(scheme_id || compressed_public_key).

The wallet discovers funds by scanning active-chain transaction outputs and
checking the active UTXO set. It excludes outputs that are already spent and
coinbase outputs that are not mature for the next block.

Payment construction uses deterministic largest-first coin selection. The
caller supplies an absolute fee in base units. The transaction contains one
recipient output and, when necessary, one change output returning to a wallet
address. Zero-valued payments are rejected.

Every input is signed using its actual spent output value. Signatures are
excluded from transaction IDs, so the wallet can sign inputs sequentially
without invalidating earlier signatures.

This first builder uses a single secp256k1 scheme for the entire transaction.
It does not yet support mixed-scheme inputs, mempool reservations, persistent
key encryption, fee-per-byte estimation, or multi-recipient transactions.