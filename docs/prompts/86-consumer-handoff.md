# 86 — Hand the driver to its consumers

**Goal.** Give SensorCore and later consumers one checked commit, an exact source
list and a clear statement of what is still unproven.

**Needs** prompts 81–85. Follow the [queue and verification rules](README.md#run-the-queue).

Read [packaging](../packaging.md), [ESP-IDF adapter](../esp-idf.md),
[qualification](../qualification.md) and
[hardware validation](../hardware-validation.md) first.

## Known facts

- SensorCore copies reviewed source instead of using the component manager. The
  limits in `idf_component.yml` therefore do not protect it.
- It uses only this library's native Ethernet adapter, together with its own
  `esp_netif` and lifecycle code.

## Work

1. **Source list.** Describe in the packaging guide how to copy the component:
   `include/`, every source and private header in `src/` and `src/esp_idf/`, and
   `LICENSE`. Name the component requirements: C++17, `esp_eth`, `esp_timer`,
   `freertos` and, privately, `esp_event`. State the supported ESP-IDF commit and
   targets.
2. **Check it.** Extend the package check with a small ESP-IDF project outside the
   checkout that has only the listed files and its own component `CMakeLists.txt`.
   Link it for both targets. Linking alone misses an unused file, so also compare the
   documented list with the files in `src/`, compare the copied files byte by byte with
   the checked revision, and check that every compiled unit lies in the copy, the SDK or
   the build folder. Test three failures: a missing private header, a changed file, and
   a compile path into another checkout.
3. **Consumer duties.** In the ESP-IDF guide, give the application's complete
   sequence on one short page and link to the details:
   - set the interface, clock direction and every pad, never the SDK's EMAC
     defaults, and give truthful transport bounds;
   - declare the port mirror and use it in every copper profile;
   - keep the order: board readiness, install, network interface, initialization,
     configuration, `reconcileSdkState`, flow control for a negotiated profile, start.
     Take the result of each operation and continue only if it succeeded;
   - after any loss of verified state, close application traffic and complete the stop
     first. Then initialize, configure, reconcile and start again, and read the mirror
     back from the driver. If the stop does not complete, or the bus stays quarantined,
     keep the port down until the documented repair or a restart;
   - after installation, keep the driver, MAC, PHY, shared bus and its mutex, glue,
     network interface, event handlers and callback context until restart, also after
     a failed start. Late received frames must still be freed. Safe removal is
     blocked by `native_rx_quiescence`.
4. **Hardware cases.** Add the S31 board as a fixture and list its cases as NOT
   RUN: first boot and identity, RMII levels and clock margin, 100/full traffic
   in both directions, PHY reset while the MAC is stopped, link flaps, and DHCP.
   For both boards add a CR3 readback after each kind of reset.
5. **Wrong-mirror experiment.** Add one separate case, NOT RUN, that records whether
   the link works without the mirror. It uses a test image that declares
   `UNSPECIFIED` and configures both flags off on a mirrored board. It needs its own
   approval, an isolated segment and a restored image afterwards. Do not add a
   bypass to the driver or the runner for it.
6. **Records.** Update qualification, feature coverage, README and CHANGELOG.
   Keep physical status as not started.

Do not tag a release or edit a consumer repository.

## Acceptance

- The copied-source project links for `esp32p4` and `esp32s31`, and the three
  negative tests fail with the expected message.
- README, AGENTS.md, qualification and variants agree on targets, SDK release and
  evidence.
- All CI jobs pass on the final pushed commit, including the queue update.
  Give the lead the open hardware cases and local evidence at review.
  After the index push passes, the lead names that exact commit to pin,
  links its CI run and lists the open hardware cases in the handoff outside
  Git. Do not make a further commit to record its own SHA.
