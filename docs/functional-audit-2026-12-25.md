# DP8382x functional bug audit

2026-12-25 · [`main` at `b3f895bd6954`](https://github.com/janhavelka/DP8382x/commit/b3f895bd69541f828c3d3186a55dc913dd88364a)

No hard functional bug was confirmed in the paths reviewed. No code change is recommended on this evidence.

## Scope and evidence

Portable PHY transport admission and receipt auditing, bind and state invalidation, operation dispatch and restoration tails, link and EEE acquisition, interface and power paths, and native ESP-IDF start, publication, stop, and SDK reconciliation.

Traced deadline admission, configuration invalidation after reset, partial transport results, reverse cleanup order, link consistency checks, next-page array bounds and accepted changes during native stop against the public contracts. The ESP-IDF adapter review was static.

On Windows with MinGW GCC 15.1, Ninja and Python 3.12, a Release build with `DP8382X_BUILD_TESTS=ON` passed all 663 CTest cases outside the `compiled_python` label. The separate tests-off consumer build passed both `portable_consumer` and `portable_cable_consumer`.

The ten compiled-fixture Python suites had intermittent failures. On the first run, `cli_hil_soak` reported a transcript mismatch in the stalled-close case. That case passed three isolated retries, and the suite passed on the next run. On that run, `cli_hil_features` and `cli_hil_interruptions_diagnostics` failed in cable and interruption scenarios. Both passed a focused CTest rerun. No run of all ten was clean, and the cause remains unresolved. These failures did not establish a reproducible driver defect.

The fixture simulated the device. Package installation, SDK linking and physical PHY testing were outside this review.

[`src/DP8382x.cpp:329-415`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/src/DP8382x.cpp#L329-L415) · [`src/DP8382x.cpp:535-758`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/src/DP8382x.cpp#L535-L758) · [`src/DP8382x.cpp:1191-1230`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/src/DP8382x.cpp#L1191-L1230) · [`src/DP8382x.cpp:1936-2127`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/src/DP8382x.cpp#L1936-L2127) · [`src/DP8382x.cpp:2270-2602`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/src/DP8382x.cpp#L2270-L2602) · [`src/DP8382x.cpp:2966-3247`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/src/DP8382x.cpp#L2966-L3247) · [`src/DP8382xConfiguration.cpp:363-485`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/src/DP8382xConfiguration.cpp#L363-L485) · [`src/DP8382xConfiguration.cpp:703-942`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/src/DP8382xConfiguration.cpp#L703-L942) · [`src/DP8382xLink.cpp:35-239`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/src/DP8382xLink.cpp#L35-L239) · [`src/DP8382xEee.cpp:651-913`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/src/DP8382xEee.cpp#L651-L913) · [`src/DP8382xInterface.cpp:482-711`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/src/DP8382xInterface.cpp#L482-L711) · [`src/DP8382xPower.cpp:24-179`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/src/DP8382xPower.cpp#L24-L179) · [`src/esp_idf/Phy.cpp:90-176`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/src/esp_idf/Phy.cpp#L90-L176) · [`src/esp_idf/Phy.cpp:604-622`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/src/esp_idf/Phy.cpp#L604-L622) · [`src/esp_idf/Phy.cpp:683-1028`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/src/esp_idf/Phy.cpp#L683-L1028) · [`src/esp_idf/PhyControl.cpp:28-145`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/src/esp_idf/PhyControl.cpp#L28-L145) · [`test/test_hil_soak.py:239-317`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/test/test_hil_soak.py#L239-L317) · [`test/cli/CMakeLists.txt:36-85`](https://github.com/janhavelka/DP8382x/blob/b3f895bd69541f828c3d3186a55dc913dd88364a/test/cli/CMakeLists.txt#L36-L85)

## Windows fixture recheck on 26 December

**Medium priority for test reliability.** The simulated serial tests still
need investigation. No physical PHY was connected and this run does not
identify a driver defect.

At `bf1766d`, the Release CLI fixture built on Windows with MinGW GCC
15.2 and Python 3.13. The full build exceeded a separate 600-second
limit. The `compiled_python` run reached its overall 1,200-second limit
after CTest recorded eight suite results. Five passed, including
`cli_hil_soak` and `cli_hil_interruptions`. Neither of the two remaining
interruptions suites has a recorded verdict from this run.

| Suite | Initial result | Separate retry on the same fixture |
| --- | --- | --- |
| `cli_hil_serial` | 17 failures and one error across 20 tests. Several assertions saw a receive deadline expire. | A full repeat of the serial suite recorded 10 failures across 20 tests. Deadline and transcript differences persisted. |
| `cli_hil_campaign` | The framing-loss test captured shorter command lists for short apply, late apply and short restore. | The affected test method passed. |
| `cli_hil_features_p22_p25` | Three DP83822H copper cases returned `INCONCLUSIVE` for EEE, LPI and the wake pattern. | The affected optional-campaign test method passed. |

The focused retries do not establish a clean run of the ten suites.
