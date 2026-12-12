# Extracted public-library evidence

First reviewed on **2026-10-26**. The catalogues record register addresses, field
masks, encodings, procedures, timings and defects observed in pinned public
sources. The [coverage matrix](../feature-coverage.md) records implemented
procedures, executable checks and physical qualification gates.

| Catalogue | Content |
| --- | --- |
| [TI core register and procedure evidence](library-ti-core.md) | DP83826 identity, MDIO, reset, link, RTOS definitions and documented source conflicts |
| [TI feature evidence](library-ti-features.md) | MCU+ ICSS and TI Zephyr controls, interrupts, LED/GPIO, clocks, diagnostics, power and timing comparisons |
| [Exact-family evidence](library-family.md) | TI RTOS/Linux and upstream Zephyr comparisons for DP83826E/A, DP83825I and DP83822 |
| [Native SDK evidence](library-sdk.md) | ESP-IDF base/MAC register access, polling, initialization and ownership limits |

## Source scope and limits

TI dedicated Ethernet RTOS, MCU+ ICSS-EMAC, TI's combined Linux/Zephyr package,
the TI Linux mirror and upstream Zephyr are primary code comparisons. The pinned
ESP-IDF source governs SDK behavior and the exact-part datasheet governs silicon
behavior. [Evaluating evidence](README.md#evaluating-evidence)
The [source index](source-code.md) and [public research catalog](public-research.md)
retain additional source and license context. Original TI datasheets and app
notes remain in the [reference archive](README.md), with unchanged hashes.

An additional GitHub search for DP83826 under TexasInstruments returned the
same RTOS material in released SDK trees. Two inspected examples are:

- [Processor-SDK-TDA private header](https://github.com/TexasInstruments/Processor-SDK-TDA/blob/77d805197ae37bcb5a0d86b707fa0a335076070a/mcu_plus_sdk/source/board/ethphy/enet/rtos_drivers/src/dp83826_priv.h),
  Git blob `37ab9b94d67687c569ac2e1e36b315fb90eb6749`: the same three-bit
  MLEDCR mask and LED1/LED3 field assignments appear at lines 153-196.
- [AM263Px SDK DP83826 implementation](https://github.com/TexasInstruments/mcu_plus_sdk_am263px/blob/dee0b767c4ebaa9b19d12b145af14046e3eee0a3/source/board/ethphy/enet/rtos_drivers/src/dp83826.c),
  Git blob `e0b64710350d764fe16ffd089fbdc5246e600039`: line 349 still passes
  the reset bit mask as a register address. Both files carry BSD-3-Clause notices.

These repeated defects are evidence of shared ancestry, not additional support
for the values. Exact datasheet comparisons and corrected vectors are in the
core/feature catalogues. Search also found generated AM263x/AM263Px API pages;
generated descriptions are not an independent silicon specification.

Targeted GitHub searches for DP83825 under nxp-mcuxpresso and DP83826 under
STMicroelectronics returned no matches in this pass. This is a bounded search
result, not a universal absence claim. No installer, undocumented binary tool,
entire vendor repository or GPL implementation was imported into the library.
The catalogues record factual observations and source pointers; actual reuse
still requires per-file license review and applicable notices.

## Register and procedure ledgers

The [register and procedure ledgers](../registers/README.md) record the exact
datasheet value, source conflicts, disposition and independent literal test.
Keep rejected code-observed values with their source references.

Some complete-chip procedures are absent from all inspected drivers. Absence
from public code does not make a documented chip feature optional or unsupported.
Use exact TI programming evidence, and keep unresolved meanings or address
translations as explicit gates. No claim here proves electrical compliance,
EtherCAT timing, packet behavior or an untested part/revision.
