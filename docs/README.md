# DP8382x documentation

Start with the [repository quick start](../README.md) to build the portable
library or ESP32-P4 and ESP32-S31 examples. Use the [device table](variants.md#software-admission)
to choose an exact part, revision, interface, and medium.

| Task | Guide |
| --- | --- |
| Bind an MDIO controller and schedule the portable driver | [Architecture](architecture.md), [API contracts](api-contracts.md), [ownership decisions](design-decisions.md), [initialization and reset](initialization.md) |
| Match a board declaration to silicon | [Identity](identity.md), [device behavior](device-behavior.md), [register map](register-map.md) |
| Integrate the native Ethernet stack or own raw frames | [ESP-IDF](esp-idf.md), [firmware integration](firmware-integration.md), [application ownership](ethercat-integration.md) |
| Select link modes and validate the negotiated or forced result | [Negotiation](negotiation.md), [forced settings](forced-settings.md), [link observation](link-observation.md), [configuration verification](reconciliation.md), [health](health.md) |
| Access registers and collect events | [Direct and indirect access](direct-access.md), [side effects](side-effect-access.md), [interrupts](interrupts.md), [event counters](event-counters.md) |
| Use loopback, BIST, TDR, or electrical stimuli | [Loopback](loopback.md), [BIST](bist.md), [cable diagnostics](cable.md), [signal quality](quality.md), [electrical controls](electrical.md) |
| Configure clocks, pins, and power | [Interfaces and clocks](interface-clock.md), [LED and GPIO](led-gpio.md), [power](power.md), [EEE](eee.md), [legacy MAC LPI](lpi.md), [Wake-on-LAN](wake-on-lan.md) |
| Use the console or verify fixture artifacts | [CLI](cli.md), [offline and serial runner](hil-runner.md) |
| Prepare a board and qualify behavior | [Qualification status](qualification.md), [P4X and S31 board profiles](board-profiles.md), [hardware validation](hardware-validation.md) |
| Check feature and register evidence | [Feature coverage](feature-coverage.md), [register ledgers](registers/README.md), [literal vectors](register-vectors.md), [TI reference archive](reference/README.md) |
| Build a consumer package or check a repo change | [Packaging](packaging.md), [contributor workflow](../CONTRIBUTING.md) |
