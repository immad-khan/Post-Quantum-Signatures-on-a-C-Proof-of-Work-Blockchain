# Transaction Authorization

A regular transaction input is authorized when:

1. Its signature scheme is recognized and implemented.
2. SHA-256(scheme_id || public_key) equals the spent output's address.
3. Its signature verifies against the transaction sighash.
4. The sighash uses the actual spent output value and the active chain ID.

The sighash commits to the transaction without signatures, the input index,
the spent output value, the scheme, and the chain ID.

Coinbase inputs do not use this authorization process.

Authorization is mandatory in UtxoSet::connect_block. Consequently,
Blockchain rejects unsigned, forged, wrong-address, wrong-value, and
wrong-chain regular transaction inputs as UTXO validation failures.

Authorization uses the current working UTXO state. This includes outputs
created earlier in the same block, so chained transactions are supported
when every input is correctly signed.

Coinbase inputs remain exempt because they create the block subsidy rather
than spending an existing output.

Only secp256k1 is currently implemented. Recognized PQ scheme identifiers
return "unsupported" until their liboqs implementations are added.
