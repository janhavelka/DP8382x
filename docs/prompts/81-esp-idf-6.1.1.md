# 81 — Move the pinned ESP-IDF release to v6.1.1

**Goal.** Build, test and package the ESP32-P4 adapter against ESP-IDF v6.1.1,
commit `051e4c4eb20346e043cdd47bc388fde75ff8af63`, in place of v6.1,
`fff9895c82d744c7237be8847347bdd1b07c6643`.

**Decision.** Keep exactly one pinned release. The consumers build with v6.1.1,
and ESP32-S31 is a preview target in v6.1 and a supported one in v6.1.1. Do not
add a release selector, manifests for v6.1 next to the new ones, or a second CI
run for v6.1.

Read [ESP-IDF adapter](../esp-idf.md),
[SDK baseline](../design-decisions.md#2-sdk-baseline-and-owned-phy-wrapper),
[host tests](../../test/esp_idf/host/README.md) and
[packaging](../packaging.md) first.

## Known facts

- Both releases are installed in `C:\esp\v6.1` and `C:\esp\v6.1.1`. They use
  the same RISC-V compiler, CMake 4.0.3, Ninja 1.12.1 and esp-clangd archive.
- The EMAC driver sources are the same in both releases.
- `esp_eth_phy_t` gains `set_master_mode` and `get_master_mode`, for 1000BASE-T
  only. Both may be null, and `esp_eth.c` then returns `ESP_ERR_NOT_SUPPORTED`
  for the two new ioctl commands. The table grows from 17 to 19 members.
- Six of the files hashed in `sdk-files.json` and `example-sdk-files.json`
  differ: `esp_eth.c`, `esp_eth_driver.h`, `esp_eth_phy.h`, `esp_attr.h`,
  `esp_idf_version.h` and the P4 `soc_caps.h`. `eth_phy_802_3_regs.h`, which
  `tools/probe_sdk_mmd.py` checks, differs as well.
- The ISR code of `esp_timer` was rewritten. The adapter's timer fence relies
  on its dispatch behavior.
- `idf: "==6.1"` in `idf_component.yml` also accepts 6.1.1, so the manifest
  does not prove which release was tested. `==6.1.1` rejects v6.1.

## Work

1. **Manifest test, before anything else changes.** The wrapper can only run its
   pinned release, so make this test while it still points to v6.1. In a clean
   copy outside the checkout, set `idf: "==6.1.1"`, enable the component manager
   and configure `basic`. Keep the component manager's own message that names this
   component and the version. An error from the wrapper or from CMake does not
   count. After item 4, repeat it with v6.1.1; it must then succeed.
2. **Re-audit.** Compare the two releases for every SDK function, macro and
   structure the adapter and both examples use. Cover the driver install, start
   and stop order, `post_attach`, link and pause publication, the MAC stop and
   MDIO limits, and the timer callback fence. Record each difference and its
   effect in [the ESP-IDF guide](../esp-idf.md).
3. **Adapter.** Leave both new vtable members null and test that the two ioctl
   commands return `ESP_ERR_NOT_SUPPORTED` without MDIO traffic or a state
   change. Fix the member count in the guide and check every other statement
   there that names v6.1 behavior.
4. **Pin.** Change the release and commit in:
   - `scripts/idf.ps1` with its help text, and `scripts/idf.cmd`;
   - `idf_component.yml` (`==6.1.1`);
   - `tools/check_package.py` (`SDK_REVISION`, `SDK_CHECKOUT` and comments);
   - `tools/probe_sdk_mmd.py` (`HEADER_BLOB`);
   - `test/esp_idf/host/verify_sdk.py`, `sdk-files.json` and
     `example-sdk-files.json`. Regenerate the manifests with the verifier's own
     write option and review the difference;
   - `test/esp_idf/CMakeLists.txt`, `test/test_package_payload.py` and any other
     test that names the release;
   - `.github/workflows/ci.yml` for both SDK checkouts and the revision check.
5. **CI constraints.** v6.1.1 still asks for `espidf.constraints.v6.1.txt`, but
   the current file differs from the frozen copy. Replace the copy in
   `.github/ci/` with the one the v6.1.1 installer used, update its checksum,
   and confirm that the `esptool` pin still satisfies it.
6. **Text.** Update the current SDK version in AGENTS.md, README, CONTRIBUTING,
   `scripts/README.md`, `test/README.md`, the guides, the example READMEs and
   the comments in the public headers. Leave dated evidence and citations of
   v6.1 source lines as they are, unless the audit checked the same statement
   again in v6.1.1. The parent `AGENTS.md` outside this repository is not part
   of this prompt.

## Acceptance

- Every registered pinned host test passes with the v6.1.1 sources: the native
  suites at 100, 333 and 1,000 Hz, and the driver, RX lifetime, example, console
  and `example_sdk_header_drift` tests at their registered rate.
- `basic`, `owner` and `adapter_link` link for `esp32p4` through
  `scripts\idf.cmd`. The archive check passes with `--consumers` and `--sdk`.
- The handoff contains both results from item 1.
- A search for `fff9895c`, and for `6.1` not followed by `.1`, finds only dated
  evidence, source citations, the constraints file name and these prompts. List
  what remains.
- All CI jobs pass on the pushed commit.
