# Public interface location

The portable C++17 headers include passive values, error helpers, pure
validators, source-cited register and field constants, and the generated
release version. See the [version workflow](../../scripts/README.md) for
metadata changes.
`DP8382x.h` declares the noncopyable, nonmovable driver facade with local binding and teardown,
restricted bounded Clause 22 and atomic MMD read/write, stable `modifyMmd`,
copied transport diagnostics, destructive acquisition, retained evidence, local
invalidation and safe interrupt/WoL updates. See the
[side-effect guide](../../docs/side-effect-access.md).
The facade also implements readIdentity, identitySnapshot and capabilities; see
[identity admission](../../docs/identity.md) for revision policy and partial output.
See the [direct-access guide](../../docs/direct-access.md) for exact access policy
and backend obligations.
See [architecture](../../docs/architecture.md) and the accepted
[ownership/call-chain decisions](../../docs/design-decisions.md).

One driver instance owns one cooperative operation/result slot. The application
serializes starts, polls, cancellations, terminal delivery and cached reads.
Invalid replacement binding preserves the existing binding. Teardown requires
an idle slot and disposition of outstanding cleanup. Copy binding-scoped
snapshots before ending. On a successful take, the common result and any
selected feature outputs belong to the caller and survive teardown.
[Operation ownership and results](../../docs/api-contracts.md#operation-acceptance-scenarios-and-examples)

Implemented C22 and MMD access each use one complete bounded batch. MMD RMW
uses five frames with a masked write
from a preceding read inside the same batch. The core owns register access policy
and chip procedure order; transport owns controller-wide exclusion and terminal
frame execution. Every destructive sample has one collector. Snapshots copy values
without I/O or clock reads. Cooperative procedures use `start...`,
`pollOperation`, `takeResult` and `cancel` under the shared conventions.

Native public headers belong only in `esp_idf/`; core headers cannot include SDK
types, allocate, use a platform clock or depend on an application framework.
Native owner entry points reconcile SDK-cached settings through supported stopped
controls and expose typed raw/feature requests. Arbitrary SDK raw frame ioctls are
rejected. The [native owner guide](../../docs/esp-idf.md) defines the implemented
lifecycle and retained-resource limits.

Doxygen must describe borrowed context/lock/buffer lifetime, non-reentrancy,
legal states, complete transaction exclusion, aggregate bounds and backend limits,
ordinary output publication versus retained partial destructive samples,
accepted/uncertain effects, separate primary/cleanup status, acknowledgement and
teardown/quiescence. Run the [strict documentation check](../../test/README.md#local-source-documentation)
from the development checkout.

`driverState` and `healthSnapshot` project initialized state and managed callback
accounting; `resetStatistics` clears only health cumulative totals. All are
bus/clock-silent. See [health](../../docs/health.md).
`startVerify` uses the same token/result slot and leaves the cleanup barrier
and semantic settings intact. Direct reads stage ordinary output, while the
collector retains consumed partial evidence. Link-down is a valid observation.
[Reconciliation](../../docs/reconciliation.md)

A failed operation can freeze a result with `cleanupOwed`. A later bounded
restoration operation has its own token and result. Result delivery preserves
the recorded cleanup debt until the owner resolves it.

Loopback start/stop sessions use the same slot and temporary-state barrier.
See [loopback ownership and fixtures](../../docs/loopback.md); activation is not
packet validation and digital's opaque companion recipe requires a HARD exit.

[BIST sessions](../../docs/bist.md) share that owner and collector. Raw
measurement validity, activity/lock evidence, source gates and restoration are
separate; no simulated counter establishes PASS or physical signal integrity.
