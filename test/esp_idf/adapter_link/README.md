# ESP32-P4 and ESP32-S31 RMII link fixture

The default build declares DP83826E. Set
`-D DP8382X_FIXTURE_VARIANT=DP83822IF` to link a revision-0 100BASE-FX RMII
leader fixture with LED_1 strap mode 1. Each DP83822 ordering grade can be
selected separately. IF and HF exercise forced 100/full and 100/half with
SDK AN disabled. I and H exercise the copper profiles below. For the DP83825I build, pass
`-D DP8382X_FIXTURE_VARIANT=DP83825I`. That configuration declares an RMII
leader supplying the MAC reference clock. Physical clock/reset timing, MDC idle
and the strapped ordering part require an identified board. Add `-D DP8382X_FIXTURE_VARIANT=DP83826AI`
or `-D DP8382X_FIXTURE_VARIANT=DP83826AE` to the build command to link the
same adapter with the corresponding revision-4 declaration. Each image keeps
the board operation gate closed at boot. [Grade and mode checks](../../../docs/identity.md)

Build from the repository root with the pinned side-by-side SDK.
Use one empty build directory per target and part. Keep the SDK configuration
and component manager lock in that directory.

```powershell
foreach ($target in 'esp32p4','esp32s31') {
    foreach ($part in 'DP83826I','DP83825I','DP83822I','DP83822IF') {
        $out = "C:/esp/build/dp-ac/$target-$part"
        .\scripts\idf.cmd -C test/esp_idf/adapter_link -B $out -D IDF_TARGET=$target -D SDKCONFIG=$out/sdkconfig -D DP8382X_FIXTURE_VARIANT=$part build
        if ($LASTEXITCODE) { throw "$target $part build failed" }
    }
    python -B test/esp_idf/check_manifest.py $target "C:/esp/build/dp-ac/manifest-$target"
    if ($LASTEXITCODE) { throw "$target manifest check failed" }
}
```

The manifest check uses a fresh directory, copies just the component and fixture
inputs, configures with the component manager enabled and checks the target in
the resulting lock. It then removes that target from the copied manifest and
requires the manager's target incompatibility diagnostic in a fresh build.

The final firmware links the actual target EMAC, native PHY factory, framework
installer, typed AN/forced configuration, SDK reconciliation, correctly typed
flow control, complete MMD access, cached getters and bounded start/stop. A
volatile application guard defaults to false, retaining those references while
booting only an identity/status message. This is linked-image evidence; it does
not establish MDIO, clocks, timing, link, physical RX scheduling or Q13 results.
The fixture uses the default 1 ms per-pin callback allowance. The board owner
must qualify it together with the reset pulse before fixture use.
The application refreshes its Git commit/tree identity on every build, independently
of the release version read from `library.json`. Archives report `unknown`.

Keep board operation disabled. Before deliberately enabling
`runBoardFixture`, review the final board/netlist, authorize the identified fixture,
verify the selected ordering grade, enhanced mode/address 0, continuous valid clocks, reset circuitry,
and measure or replace the conditional transport bounds. The source's
`{fixedUs=2000, frameUs=1500, clockLagUs=1}` values are **unmeasured conditional
application assumptions**, as are `notificationUs=101000` and the aggregate
`callbackBudgetUs=1000000`; none is an SDK or silicon timing guarantee. The SDK nominal
1000 us MDIO polling allowance excludes scheduler delays and cannot prove them.
The 1000 us RESET_N assertion is application policy; R21/C24 requires actual
waveform qualification. The clock timestamp attests continuously valid PHY/MAC
clock conditions at the observed time; it cannot detect a missing oscillator.

The SDK runs periodic link observation on the shared `esp_timer` task. The P4
fixture configuration used `CONFIG_ESP_TIMER_TASK_STACK_SIZE=3584` bytes.
For the November 18 second-round correction, P4 GCC 15.2.0 `-fstack-usage` reported 304
bytes for `getLink`, 512 for `readLinkStatus`, 416 for the core batch call
and 160 for the native MDIO backend. Those four nested frames account for
1392 bytes before entering the SDK MAC. The separate verified-settings check uses
448 bytes; it is not nested inside the MDIO chain. The timer dispatcher, MAC, event posting and error logging also use
this stack. The pinned SDK adds `TASK_EXTRA_STACK_SIZE` to the configured
size in `esp_system/include/esp_task.h`. Qualification requires high-water
measurements under the application's release build, enabled logging and
worst-case link/error traffic, with headroom for its callbacks. The fixture
has no physical stack measurement.

## Fixture wiring

The table uses committed sources in the two read-only EasyEDA repositories,
both clean at inspection. The application takes 50 MHz from the PHY. Reset
is active low. The fixture never drives the interrupt pad, which is an
active-low power-down input at reset.

| Signal | ESP32-P4X | ESP32-S31 |
| --- | --- | --- |
| MDC, MDIO, reset | 54, 0, 39 | 4, 10, 5 |
| REF_CLK input | 50 | 13 |
| TX_EN, TXD0, TXD1 | 49, 41, 42 | 12, 8, 9 |
| CRS_DV, RXD0, RXD1 | 51, 52, 53 | 15, 19, 18 |
| Unused PHY_INT_N | 48 | 1 |

- `ESP32P4X-EasyEDA-PCB` at `e870da7e5bf4a18f8c7c09a67b913bf07f84fbdb`
  supplies `docs/ethernet-mcu.md` and `docs/firmware-pin-rules.md`.
- `ESP32S31-EasyEDA-PCB` at `97c00af753d2da6439a9cb97728dc793e9eab324`
  supplies `docs/pin-plan.csv`, `docs/pin-plan.md` and `docs/firmware-notes.md`.
  Use RMII set 1. GPIO13–19 switch together. Leave GPIO14, 16 and 17 free.
  The SDK default selects RGMII, drives GPIO13 and uses management pins 5/6.

Compile-time assertions in [main.cpp](main/main.cpp) check the actual MAC
configuration and reset pad against board literals, including clock direction
and the SDK's default DMA bursts of 32 on P4 and 16 on S31. Both boards fit
a mirrored DP83826I. The [shared profile](../../../docs/board-profiles.md) supplies
pins, external clock input, USB Serial/JTAG with no secondary console
and both swaps for negotiated and forced copper. FX leaves the mirror
unspecified. The fixture keeps its own part, mode, medium, strap and clock
declarations. P4 defaults to minimum v3.0. Confirm the fitted revision.
Keep it disabled. RMII timing and levels, clock margin, sustained traffic and
MAC behavior when PHY reset interrupts REF_CLK are unmeasured.

## Optional lifecycle

The optional copper route prepares readiness before install, performs NONE initialization
and verified 100/full autonegotiation configuration, reconciles SDK AN state,
disables MAC flow control with the already-clear PHY pause advertisement, and
reads MMD 31 offset `0x0018` through one owner batch. It checks the SDK AN cache,
starts, waits 100 ms and stops. It then configures forced 10/half with manual
MDI routing, reconciles SDK state, checks cached AN is disabled, starts, waits
100 ms and retires. The flow route avoids the pinned SDK's defective shared
`bool*` / `uint32_t*` ioctl argument. Speed/duplex getter output is explicitly
the SDK publication cache, which can be default or stale, not immediate
desired-setting readback. These short
intervals do not qualify completed negotiation, partner compatibility or link.
Each operation and lifecycle attempt has an aggregate deadline and finite polling
cap. A static RX callback drops/frees every received frame. After successful
install, the driver, MAC, PHY, bus mutex and all contexts remain alive until system
restart, including initialization or start failure. Reusable destruction remains
BLOCKED by `native_rx_quiescence`; there is no uninstall path in this fixture.
