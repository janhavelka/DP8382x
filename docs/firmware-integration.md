# Mapping PHY evidence into firmware

Use the [packaging guide](packaging.md) to select the portable CMake target or
the pinned ESP-IDF component for ESP32-P4 or ESP32-S31 (RMII). Record the firmware source, SDK and
build identity separately from the library release version.

Give each physical PHY one application owner, one `DP8382x::DP8382x` instance and one endpoint context. Bind the board-declared part, address and MAC interface after establishing board readiness. Route all requests for that instance through its owner, including cached reads. The owner can copy a snapshot and release ownership before delivering it to a display or network task. The [two-instance application](../examples/portable/basic/README.md) shows this boundary with an ordinary C++ event loop.

### Mapping table

| Library evidence | Firmware interpretation and action |
| --- | --- |
| `Status::code` | Branch on `Err`. A start returning `IN_PROGRESS` has admitted work. The detail of a `BUSY` refusal identifies the reason. A controller acquisition can return `MDIO_TIMEOUT` before launching a frame. Use the attempted-frame count in the batch receipt to determine whether any frame started. A refusal due to the aggregate frame or time budget returns `OPERATION_TIMEOUT`. |
| `Status::detail` | Preserve the full signed value together with its code. Interpret library details in the corresponding enum's domain. In the example, `MDIO_TIMEOUT/-37` carries the backend diagnostic. Keep release and mutation evidence alongside it. |
| `Status::msg` | Display the immutable static text. Use `code` and its applicable detail for machine decisions. |
| `operationSnapshot()`, `pollOperation`, `takeResult` | Correlate requests by **instance and token**. Two drivers can issue the same token number. A running operation gets another bounded turn when due. In `RESULT_PENDING`, take once into caller storage. Successful delivery can contain an error in `OperationResult::status`. |
| `mutationAttempted`, `mutationCompleted`, `mutationPossible`, `failingBatch` | Preserve the attempted/completed prefix, primary error, release status and possible semantic effect. A selector write alone does not establish a target write. A timeout can follow an applied target write. |
| `cleanupOwed`, `temporaryMayBeActive`, `persistentRestored` | Keep terminal flags with each result. Consult the current operation snapshot before admitting more work. For a configuration barrier with no temporary state, the owner can explicitly admit a fresh configuration. Give it its own deadline, token and result. A verification cannot clear the barrier. |
| `healthSnapshot()` and `transportSnapshot()` | Map managed traffic state, streaks and timestamp validity to transport health. The transport snapshot supplies batch counts, release evidence, clock faults and malformed reports. A valid link-down observation can accompany `DriverState::READY`. |
| `settingsSnapshot()` | Publish desired settings when `desiredValid`. Publish current observed settings only when `observedValid && !observedStale`. Report trust independently as `UNKNOWN`, `DIRTY` or `VERIFIED`. After a possible write, firmware may have new intent and only historical readback. |
| `readLinkStatus()` and `linkSnapshot()` | Schedule refresh explicitly. To publish current tracked link from the cached copy, require `valid && !stale && changeTracked`. An ordinary FX observation is untracked. Speed and duplex also require `resolvedModeValid`. Pause requires `pauseValid`. A failed refresh can leave these flags set on a historical observation. Require `timeValid` and a trusted clock for age. Bound age from `observedSinceUs` to the owner's current time upper bound. |
| Application readiness | Evaluate board readiness, acceptable configuration and fresh resolved link against application policy. Add MAC, network or EtherCAT readiness from their respective owners. The host example reports link down and has no network session. |

The structure follows the ownership pattern in FieldCore-node's `Ina228Module`. Its `mapLibraryStatus` translates a typed error in operation context. Its `mapJobEffect` adds write-effect information. For MDIO, retain the signed backend detail and the effect in distinct fields so both survive a failed write. Its `snapshot` and `copyStatus` illustrate copying cached values for other consumers. Firmware may use its own status and request types. The development checkout records the [source paths and audited revision](https://github.com/janhavelka/DP8382x/blob/fdf78f97948c3e97c116de21b2c7e84c44b68810/docs/reports/implementation/68-portable-owner-consumer.md#source-audit).

### Recovery after an uncertain configuration write

The [portable owner](../examples/portable/basic/main.cpp) simulates an
advertisement write that takes effect before `MDIO_TIMEOUT`. It copies the
terminal result with `takeResult` and checks the current operation and
transport snapshots. The configuration barrier permits a new
`startConfigure` after the owner has established controller reuse, a valid
clock and absence of an active temporary mode. The example uses a fresh
100,000 microsecond deadline and 128-frame budget, schedules bounded
`pollOperation` turns, and takes the second result. The application requires
`persistentRestored` and a cleared barrier before detach. Keep the primary
failure with its original token even after restoration passes.

On either ESP-IDF target, stop and fence the application before maintenance. If the controller was
quarantined, first establish external idle and re-arm its admission under the
[native recovery contract](esp-idf.md#recovering-a-quarantined-shared-controller).
Use the restoration route permitted by the current cleanup obligation. Once
settings are verified, reconcile the stopped SDK state and apply flow control
for negotiated profiles before starting. Require fresh mirror and resolved
link evidence and application readiness before admitting traffic.
[Native consumer checklist](esp-idf.md#consumer-checklist)

### Bus and resource lifetime

The instance owner serializes calls to the driver. The controller owner separately serializes an entire terminal MDIO batch across every participant. The indirect selector, address, data and dependent write share one acquisition. Keep the original deadline, stop on the first failure, and report release even if the primary operation failed. Release the controller before a hardware wait, another scheduler turn or output. A lost release or uncertain controller idle state requires shared quarantine. [Transport contract](direct-access.md)

Keep the endpoint context, clock, controller and any callback dependencies alive until all callers are quiescent and every terminal callback has returned. Cancellation freezes the operation result. Taking it frees the result slot while preserving any cleanup obligation. Keep the original result, explicitly admit any required restoration and check its result before detaching. If restoration fails, keep resources owned until the OP-10 external disposition is established. Hard-reset silence applies to other PHYs on the same controller and can outlive a binding. [Operation and cleanup contracts](api-contracts.md)
