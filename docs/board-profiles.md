# ESP32-P4X and ESP32-S31 board profiles

[BoardConfig.h](../examples/esp_idf/basic/main/BoardConfig.h) selects one
profile from the SDK target for both examples and the adapter link fixture.
The board gate stays closed. Match the fitted assembly and the exact image
before any [physical run](hardware-validation.md#first-physical-run).

| Signal or setting | P4X | S31 |
| --- | --- | --- |
| SDK target / `board_profile` | `esp32p4` / `p4x` | `esp32s31` / `s31` |
| MCU or module | ESP32-P4NRW32X | ESP32-S31-WROOM-3-N16R16V |
| MDC / MDIO | GPIO54 / 0 | GPIO4 / 10 |
| RMII REF_CLK input, 50 MHz | GPIO50 | GPIO13 |
| TX_EN, TXD0, TXD1 | GPIO49, 41, 42 | GPIO12, 8, 9 |
| CRS_DV, RXD0, RXD1 | GPIO51, 52, 53 | GPIO15, 19, 18 |
| RESET_N, active low | GPIO39 | GPIO5 |
| PHY_INT_N, input only | GPIO48 | GPIO1 |
| Console | USB Serial/JTAG only | USB Serial/JTAG only |
| U5, mode, management address | DP83826IRHBR, ENHANCED, 0 | DP83826IRHBR, ENHANCED, 0 |
| Copper port | Mirrored | Mirrored |

## Source and straps

The following revisions in `../EasyEDA/` were clean when checked. Compare
the pin records with the committed schematic exports when updating a profile.

- `ESP32P4X-EasyEDA-PCB` at `e870da7e5bf4a18f8c7c09a67b913bf07f84fbdb`.
  See `docs/ethernet-mcu.md`, `docs/firmware-pin-rules.md` and
  `current/2026-12-25c-i2c-io/final/ESP32P4X.epro2`.
- `ESP32S31-EasyEDA-PCB` at `97c00af753d2da6439a9cb97728dc793e9eab324`.
  See `docs/pin-plan.csv`, `docs/pin-plan.md`, `docs/firmware-notes.md`
  and `current/2026-12-25g-turns/ESP32S31.epro2`.

In both exports R38 pulls U5.1 (ModeSelect) up to PHY_VDDIO_3V3 for
ENHANCED mode. U5.30/29/28 are PHY_ADD0/1/2 with low defaults.
U5.30 goes through R34 (470 ohms) to the green LED at RJE.9 with RJE.10
grounded. U5.29 and U5.28 are open. This gives address 0 by design.
Verify the sampled levels, strap readback, address response and ENHANCED
ID on the fitted board. See [TI SNLS647I](reference/README.md), section 5
and table 8-10.

U5.4/5/6/7 (RD-, RD+, TD-, TD+) reach RJE.1/2/6/7 (TD+, TD-, RD+, RD-).
The copper configuration owns both [mirror bits](forced-settings.md#port-mirror-declaration).
Check CR3 at 0x0B under mask `0x0060` after configuration and reset replay.
Keep both swaps set for AN and forced profiles. The fixture shares this
routing on copper and leaves the mirror unspecified on fiber. It keeps
its own part, medium, mode, strap and clock declarations.

## Pin and console constraints

- Never drive PHY_INT_N. U5.21 starts as an active-low power-down input
  with pull-up R19. Only a separate qualified procedure may select the
  PHY interrupt output. The examples poll for link and leave the pad alone.
- P4X uses the RMII IO_MUX pads in the table. Retire the old MDC 40,
  MDIO 39, reference 44 and reset 54 image. It can drive reset and MDC
  incorrectly. UART0 overlaps GPIO37/38 I2C. Check ROM activity on GPIO37
  at reset independently of the USB-only SDK settings.
- S31 uses RMII set 1. GPIO13-19 switch together. Reserve 14, 16 and 17.
  Card detect is on GPIO11 since `458c67a`. Never use the earlier MDC 11
  and reset 1 mapping. SDK defaults would select RGMII, drive GPIO13
  against the PHY clock and use SMI pins 5/6. Replace both unions and SMI
  explicitly. Record the actual Ethernet MAC address and check uniqueness.
  ESP-IDF v6.1.1 uses a locally administered address by default on S31.

See the pinned SDK pad tables for
[P4](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/components/esp_hal_emac/esp32p4/emac_periph.c)
and [S31](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/components/esp_hal_emac/esp32s31/emac_periph.c).

## Before board admission

1. **P4 fitted stepping is unconfirmed** (firmware pin rule R9, question 98).
   Record U1 and verify image compatibility. All three P4 builds lower the
   SDK minimum from v3.1 to v3.0 with `CONFIG_ESP32P4_REV_MIN_300=y`.
   Earlier silicon requires a different build. Confirm S31 revision support
   against the pinned SDK too.
2. Trace the supply source and measure both PHY rails and their sequence.
   L1.2 and L3.1 now share the `3V` net with other loads. Verify levels
   and stability under load on the assembly.
3. Check X2 at 25 MHz and the PHY-supplied 50 MHz input through R27
   (P4X 0 ohms, S31 22 ohms), including stability after reset and the
   MAC response to clock interruption. Keep MCU pins from biasing straps.
4. Measure assertion and release at U5.32 with R21/C24 (10 kOhm, 10 nF).
   The 25 us minimum is specified without debounce capacitors. A requested
   1 ms assertion cannot qualify this RC waveform. Observe the [clock and
   readiness rules](initialization.md#board-readiness-and-ownership) and
   keep SMI silent for at least 50 ms from power-up and 2 ms from release.
5. Check the effective console, reset-silent attachment, granted actions,
   peer, timing budgets and recovery procedure on the identified fixture.

## Link policy

Both examples advertise **100 Mbit/s full duplex** with autonegotiation.
Check the resolved link before admitting the planned EtherCAT drive port.

The library also supports 10 Mbit/s. Test that mode with a separate
configuration. Keep the drive port restricted to 100 Mbit/s full duplex.

EtherCAT master software and its timing qualification belong to the final
application. Ordinary Ethernet networking is a separate initial test use of
the same MAC/PHY hardware.
