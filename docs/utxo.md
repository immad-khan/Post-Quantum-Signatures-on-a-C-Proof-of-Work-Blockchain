# UTXO State

Each unspent output is indexed by an OutPoint:

    (transaction ID, output index)

Each UTXO entry stores:

- The transaction output
- The height at which it was created
- Whether it was created by a coinbase transaction

## Regular transaction rules

The UTXO layer currently checks:

- At least one input and one output
- No repeated input within a transaction
- Every referenced output exists and is unspent
- Coinbase outputs are mature
- No zero-valued outputs
- No input or output value overflow
- Total output value does not exceed total input value
- Newly created OutPoints do not already exist
- Every regular input has a valid signature for its spent output and chain

The difference between input and output value is the transaction fee.

A coinbase created at height H can be spent at height S when:

    S >= H + coinbase_maturity

With maturity 10, an output created at height 0 is first spendable at
height 10.

Non-coinbase outputs created earlier in the same block may be spent by a
later transaction in that block.

## Atomic updates and undo

Block application uses a temporary copy of the UTXO set. If any transaction
fails, the original UTXO set remains unchanged.

Every erased or created entry is recorded in an undo log. Replaying that log
in reverse restores the previous state, including blocks containing chained
transactions.

Undo logs must only be used for the most recently connected block, in reverse
chain order. They are internal trusted state, not untrusted network input.

## Current limits

This component does not verify block headers, Merkle roots, or proof of work.

Those checks remain separate. The UTXO set is integrated into the in-memory
active chain. Genesis creates the initial UTXO state, successful block
connections update it atomically, and disconnecting the active tip restores
the previous state using undo data.

## Fee reporting

On a successful block connection, the UTXO layer can report the sum of all
regular transaction fees. Coinbase transactions do not themselves contribute
fees. The Blockchain component uses this value to limit the coinbase reward.

A block connection is still atomic when fee reporting is enabled.

Block timestamp and serialized-size checks are enforced by the Blockchain
component before UTXO state is committed.
