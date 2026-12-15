# Transaction Authorization

A regular transaction input is authorized when:

1. Its signature scheme is recognized and implemented.
2. SHA-256(scheme_id || public_key) equals the spent output's address.
3. Its signature verifies against the transaction sighash.
4. The sighash uses the actual spent output value and the active chain ID.

The sighash commits to the transaction without signatures, the input index,
the spent output value, the scheme, and the chain ID.

Coinbase inputs do not use this authorization process.

The authorization component is currently standalone. It is not yet called by
Blockchain or UtxoSet, so existing unsigned test transactions are not yet
rejected by full block connection. Mandatory integration is the next
milestone.

Only secp256k1 is currently implemented. Recognized PQ scheme identifiers
return "unsupported" until their liboqs implementations are added.