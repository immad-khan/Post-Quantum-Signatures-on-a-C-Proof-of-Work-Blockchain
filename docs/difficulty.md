# Difficulty Adjustment

The demonstration chain retargets every 20 blocks. Its target block interval
is 10 seconds, so the expected adjustment timespan is 200 seconds.

At next height H, where H is a nonzero multiple of 20:

    actual = timestamp(H - 1) - timestamp(H - 20)

A negative difference is treated as zero. The actual timespan is clamped to:

    [max(1, expected / 4), expected * 4]

The target is then calculated using exact integer arithmetic:

    new_target = floor(old_target * clamped_actual / expected)

Additional rules:

- A lower target means greater difficulty.
- A calculated zero target is raised to target 1.
- The result is capped by the configured proof-of-work limit.
- Conversion back to compact form can discard low-order precision.
- Between adjustment boundaries, the parent difficulty is inherited.

OpenSSL BIGNUM is used only for exact integer arithmetic. The adjustment is
deterministic and does not use floating-point calculations.

The current proof-of-work limit is compact value `0x207fffff`. The initial
development difficulty remains `0x2000ffff`.

Timestamps alone do not establish real elapsed time. The timestamp and
proof-of-work rules must be considered together, and this remains an
educational chain rather than production consensus software.
