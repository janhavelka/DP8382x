# 82 — Support ESP32-S31 over RMII

**Goal.** Make `esp32s31` a second supported target of the native adapter, over
RMII, and prove it with a linked image in CI. Prompt 85 moves the examples.

**Needs** prompt 81: S31 is only a preview target before ESP-IDF v6.1.1.

Read [ESP-IDF adapter](../esp-idf.md), the
[adapter link fixture](../../test/esp_idf/adapter_link/README.md) and
[interfaces and clocks](../interface-clock.md) first.

## Known facts

- `esp_eth` uses the same MAC driver source for P4 and S31.
- **The S31 defaults are for another board.** `ETH_ESP32_EMAC_DEFAULT_CONFIG()`
  selects RGMII, MDC on GPIO5, MDIO on GPIO6 and a transmit clock output on
  GPIO13. GPIO13 is the RMII reference clock input, which the PHY drives.
  `adapter_link/main/main.cpp` never sets `.interface`, so a plain target change
  would build an RGMII image.
- S31 RMII set 1 is REF_CLK 13, TX_EN 12, TXD0 8, TXD1 9, CRS_DV 15, RXD0 19 and
  RXD1 18. GPIO13–19 switch to Ethernet as one group. A second set needs a pad
  that the chip does not bond out, so set 1 is the only usable one.
- The S31 default DMA burst length is 16. P4 uses 32.
- `src/esp_idf/Phy.cpp` refuses RGMII for DP83822 on every target
  (`unavailableOnP4`), and its message names ESP32-P4. `native.cpp` checks that
  text.
- `PhyConfig::pinnedP4Mac` declares that the caller passes the SDK's own EMAC.
  Two behaviors depend on it: a valid `set_link` cannot fail, and
  `ESP_ERR_INVALID_STATE` from an MDIO call means that no command was issued.
- The raw owner example sends a frame while it holds the admission gate. The
  guide allows that only for P4, with one task and the TX mutex off.
- The fixture selects fiber for DP83822IF and HF, but the ESP-IDF guide calls
  those builds copper.
- An ESP32-S31 image has chip ID `0x0020`; a P4 image has `0x0012`.
- CI builds with `IDF_COMPONENT_MANAGER=0`, so nothing tests the `targets` list
  in `idf_component.yml`.

## Work

1. **Audit S31 first.** In the v6.1.1 sources, follow the S31 branches of the MAC
   for both behaviors behind `pinnedP4Mac`, and for MDIO busy and timeout
   returns, pause, link publication, stop, and the timer fence. Also check the
   owner example's transmit path: blocking, buffer lifetime, cache handling and
   locks. Record one decision per target for each of three points:
   - valid `set_link` cannot fail;
   - `ESP_ERR_INVALID_STATE` means that no MDIO command was issued;
   - the owner may send a frame inside the admission gate.

   If one of the first two is not proven for S31, split the flag and leave that part
   off. If the third is not proven, the owner example refuses to send on S31 without
   calling the SDK, and a test shows it.
2. **Name.** If both behaviors hold on both targets, rename `pinnedP4Mac` to
   `pinnedEspMac` everywhere and document the two guarantees. Otherwise use the
   separate declarations from step 1 and test each independently. The caller
   must opt in because it may supply another MAC on either target. Keep the
   tests that inject both failures with the relevant declaration on and off.
3. **RGMII.** Keep refusing it on both targets, before allocation, clock reads
   or MDIO. Rename the helper and use one message without a chip name: "Native
   adapter does not support RGMII". Explain in the guide that P4 has no RGMII and
   that the S31 RGMII path is untested with a 10/100 PHY. Update the assertions.
4. **MII.** Do not change its admission. The SDK routes MII on both targets. State
   in the guide that no S31 MII image has been linked or tested.
5. **Component and instructions.** Add `esp32s31` to `targets` and correct the
   description. Extend the supported scope in this repository's AGENTS.md, README,
   CONTRIBUTING, architecture and variants to ESP32-S31 over RMII, linked but
   unmeasured. Update the SDK and hosted CI instructions in `scripts/README.md`
   and `test/README.md`, including job and artifact expectations.
6. **Link fixture.** Set the interface, clock direction, clock pad, data pads,
   MDC, MDIO and reset explicitly for each target. Take both pin sets from the
   table in [prompt 85](85-board-profiles.md#known-facts), following its board
   revision checks now. Update that table if the committed wiring has changed.
   Leave example migration for 85. Reject any other target in CMake. Keep
   the SDK default for the DMA burst and keep the execution guard closed.
   Correct the guide's text about IF and HF.
7. **Other P4 assumptions.** Search `src/esp_idf`, `include/DP8382x/esp_idf` and
   the shared example code for `P4`, `ESP32P4` and `SOC_`. Remove or correct what
   is no longer true.
8. **CI.** Add an S31 firmware job, or a matrix entry, that installs only the S31
   tools and links `adapter_link` for DP83826I, DP83825I, DP83822I and DP83822IF.
   Check the chip name and ID, and put the target in the artifact name. The P4 job
   keeps its examples, default DP83826E fixture and archive check. Also link
   the four listed parts on P4 locally or in CI. Use a separate build
   directory and `SDKCONFIG` for each target and part. Prompt 85 adds the
   S31 examples.
9. **Manifest check.** For each target, configure `adapter_link` in one isolated
   copy with the component manager enabled and no lock file, `sdkconfig` or
   `managed_components`. It must succeed. Then remove that installed target from the
   copied manifest. It must fail with the component manager's own message about this
   component's targets.

## Acceptance

- `adapter_link` links for both targets with the four parts above. The S31 image
  has chip ID `0x0020`.
- A test compares every pad, the interface and the clock direction of both
  fixtures with literal expected values. It fails if S31 keeps RGMII or a default
  management pin.
- Portable and pinned host suites pass, including RGMII refusal with and
  without the MAC guarantees selected in steps 1 and 2.
- The guides state what is linked on S31 and what is unmeasured: RMII timing and
  levels, clock margin, sustained traffic, and MAC behavior when a PHY reset
  stops the 50 MHz clock.
- All CI jobs pass on the pushed commit.
