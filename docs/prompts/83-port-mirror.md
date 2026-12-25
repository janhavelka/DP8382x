# 83 — Declare the port mirror and detect its loss

**Goal.** Make the mirrored wiring a board fact that the driver enforces, and
notice when a PHY reset has cleared it.

Read [forced settings](../forced-settings.md#legal-profile-matrix),
[link observation](../link-observation.md),
[initialization](../initialization.md) and
[API contracts](../api-contracts.md) first.

## Why

On both current boards the PHY is mounted so that its pairs reach the connector
mirrored. Register CR3 (`0x000B`) must then have bits 6 (polarity swap) and 5
(pair swap) set, mask `0x0060`. Three events clear both bits: power-up, RESET_N
and a hard reset through PHYRCR bit 15. The datasheets say that the PCS reset
(BMCR bit 15) and the digital restart (PHYRCR bit 14) keep them. The mirror must
be correct before the link is used, whichever reset happened.

## Known facts

- `LinkSettings::crossover.swapPair` and `swapPolarity` map to those bits.
  `startConfigure` writes CR3 before it restarts negotiation and verifies it in
  the final readback, before it reports success. When a profile exists, every
  kind of initialization applies it again. The native adapter does not start
  before a verified configuration. **Keep this order.** The PHY may negotiate
  shortly before the final readback, but the MAC stays stopped until it passes.
- **Gap 1.** An otherwise valid profile that leaves both flags at their default
  clears the bits, verifies the result as correct and starts. Both examples do so.
- **Gap 2.** Link polling reads ten frames, `10 01 01 00 04 05 06 19`, then
  `10 01`. It never reads CR3, and `_retainIndependentSettings` has no CR3 case.
  A reset outside the driver's control is noticed only if it changes BMCR, ANAR
  or PHYCR. A profile that advertises all four modes without pause can match the
  values after reset, so a lost mirror can go unnoticed.
- **A mismatch in BMCR, ANAR or PHYCR is not a good model.** It only makes the
  settings dirty. The same call still returns a valid link sample, and after a stop
  a new configuration is enough to start again. A lost mirror means that the PHY
  lost its register contents, including the 10BASE-Te setup that only
  initialization writes.
- **A working link does not prove the mirror.** Auto-MDIX can correct swapped
  pairs, and 100BASE-TX does not depend on polarity. Only a CR3 read proves it.
- A batch holds at most eight frames. The native callback already allows 16. No
  register ledger lists a side effect of reading CR3.
- The driver also creates copper profiles itself, always without the mirror:
  `bind` for a DP83822 with a fiber boot medium, loopback and BIST
  (`DP8382xDiagnostics.cpp`), and compliance (`DP8382xElectrical.cpp`). The
  cable-break recipe writes the whole CR3 word.

## Work

1. **Declaration.** Add an enum with `UNSPECIFIED`, `NORMAL` and `MIRRORED`, and
   a field of that type to `Config`, next to the other board wiring facts. The
   default `UNSPECIFIED` accepts the same profiles as today. Reject an unknown
   value, and any value but `UNSPECIFIED` with fiber, when the binding is
   validated.
2. **Refusal.** With `NORMAL` both flags must be off, with `MIRRORED` both must be
   on. Refuse any other copper profile with `INVALID_CONFIG` and a new
   `ConfigDetail`, before a callback, a clock read or a change of desired settings.
   Do not correct it silently. This covers negotiated and forced profiles, and
   DP83822, whose flags are otherwise independent. The existing rules run first and
   keep `LINK_COMBINATION`.
3. **One validator.** `validateLinkSettings` and `validateConfiguration` cannot see
   the declaration. Add overloads that take it, and use them in the core, in the
   native `startConfigure` and in the CLI's validate command, so that validate and
   apply give the same answer.
4. **Profiles the driver creates.** Take both flags from the declaration in the
   `bind`, loopback, BIST and compliance profiles. The cable-break recipe is the
   only exception: its hard reset and the next initialization restore the mirror.
   Check the cable, quality and analog sessions for further CR3 writes. Correct
   the text in [loopback](../loopback.md).
5. **Detection.** Read CR3 in every copper observation, with `0B 10 01` as the
   second batch, so that the final PHYSTS and BMSR reads stay last. Compare the two
   bits with the last copper profile that the driver verified, whatever the
   declaration is. A reset usually changes ANAR as well. The first batch, a raw read
   or a verification then makes the settings dirty first. That must not hide the
   mirror loss from this or a later observation, or let a configuration alone
   repair it. The comparison ends when the driver writes the two bits,
   invalidates the device or binds again. Other CR3 bits do not count.
6. **Result of a mismatch.** Use the path of an observed register reset:
   - `readLinkStatus` returns `INVALID_CONFIG` with `DEVICE_INVALIDATED` and leaves
     the caller's output unchanged. The cached link becomes stale. If a later frame,
     the bus release or the deadline fails as well, return that error and keep the
     invalidation, as an observed reset does today.
   - The device is no longer initialized. `startConfigure`, verification and SDK
     reconciliation cannot restore it. A completed initialization with its replay
     does.
   - A CR3 read that failed delivers no value and proves no mismatch.
   - The native adapter requires a stop. It withdraws UP if it had published one.
7. **Bounds.** An observation now needs 11 frames and `B(8)+B(3)`. Update core
   admission, the factory check of `callbackBudgetUs`, public comments and guides.
   Fiber observation keeps its four frames. Known places outside the core:
   - `examples/portable/basic/main.cpp` passes a budget of 10 frames;
   - `discoveryAdmission` in `test/esp_idf/host/native.cpp` uses a frame time that
     no longer fits `callbackBudgetUs`;
   - the `observe_link` entries in `docs/registers/dp83826i.json` and
     `dp83826a-procedures.json`, and the check in `test/test_a_ledger.py`.
8. **Reporting.** Add the raw CR3 word to the link snapshot. Show the declared
   mirror and the bits of the last verified readback in the CLI. Update the
   runner's parser and its tests with the output.

## Tests

Use literal register values, not values computed by the driver:

- Each declaration with each flag combination, for every variant, negotiated and
  forced, including the order of the two error details. A refusal leaves output,
  desired settings and traffic unchanged.
- CR3 is written before negotiation restarts and read back before the operation
  succeeds, for each reset kind. A failed readback never reports success. Bits
  outside `0x0060` keep their value.
- Verified mirror `0x0060`, every other observed register equal to its value after
  reset: clear both bits, and in separate cases each single bit. The next poll
  reports the loss. The same for a normal board whose bits become set, for
  `UNSPECIFIED`, and for DP83822 with one flag.
- Both batches differ: ANAR changed in the first and the mirror cleared in the second.
  A new initialization is required, not only a new configuration.
- After the loss, stop followed by configuration alone, verification alone or SDK
  reconciliation alone does not allow a start. A failed or cancelled
  initialization does not either.
- Through the native adapter: a loss in the synchronous first poll of `start` fails
  the start and publishes no DOWN, because there was no UP. A loss after UP publishes
  DOWN once. A failed DOWN notification leaves the existing repair obligation. UP
  returns only after stop, initialization, configuration and reconciliation.
- A changed CR3 bit outside the mask causes no mismatch. A temporary session of the
  driver causes none.
- Frame budgets 10 and 11, a failed CR3 read, and a changed CR3 value followed by a
  failure of each of the two remaining reads, of the bus release and at the exact
  deadline.

## Acceptance

- Portable Debug and Release suites, the sanitizer builds and the pinned SDK
  suites pass. The archive consumers build.
- [Link observation](../link-observation.md), [API contracts](../api-contracts.md),
  [ESP-IDF](../esp-idf.md), [forced settings](../forced-settings.md) and the
  [literal vectors](../register-vectors.md) describe the 11-frame observation.
- The guides say that the interaction of the mirror with Auto-MDIX is unmeasured
  (hardware case Q11).
- All CI jobs pass on the pushed commit.
