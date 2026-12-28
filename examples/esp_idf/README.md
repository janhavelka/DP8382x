# ESP-IDF examples

Build either application for ESP32-P4X or ESP32-S31 with the
[pinned side-by-side ESP-IDF v6.1.1 setup](../../scripts/README.md#esp-idf-builds).
From the repository root in PowerShell, start with empty build directories.
Each application and target has its own generated configuration and lock.

```powershell
foreach ($target in 'esp32p4','esp32s31') {
    foreach ($app in 'basic','owner') {
        $out = "C:/esp/build/dp-ac/$target-$app"
        .\scripts\idf.cmd -C examples/esp_idf/$app -B $out -D IDF_TARGET=$target -D SDKCONFIG=$out/sdkconfig build
        if ($LASTEXITCODE) { throw "$target $app build failed" }
    }
}
```

- [Ordinary Ethernet and IP](basic/README.md) uses the MAC, native PHY owner
  and `esp_netif` DHCP. It reports cached PHY, link and IP state and runs
  a finite stop/start cycle when the board is enabled.
- [Raw frame owner](owner/README.md) requires fresh 100/full link evidence
  before admitting a frame session. It uses bounded queues and keeps test
  transmission disabled by default. An EtherCAT application owns its master,
  scheduling and servo behavior. [Frame ownership](../../docs/ethercat-integration.md)

The [board profiles](../../docs/board-profiles.md) select the pins,
external 50 MHz RMII reference, DP83826I in ENHANCED mode at address 0
and mirrored copper. Both applications leave `DP8382X_BOARD_READY` off.
The commands only build images. Confirm the fitted revision, wiring,
supply, reset, clocks and timing bounds before board admission.

## Console selection

The target-specific defaults require primary USB Serial/JTAG and no
secondary console, even when the board gate is closed. Check each
generated `sdkconfig` for `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y`,
`CONFIG_ESP_CONSOLE_SECONDARY_NONE=y`, `CONFIG_LOG_VERSION_1=y` and
a disabled `CONFIG_DP8382X_BOARD_READY`. P4 must also show
`CONFIG_ESP32P4_REV_MIN_300=y` and `CONFIG_ESP_REV_MIN_FULL=300`.
The shared board header rejects other consoles. UART0 is a separate
transport test build only. GPIO37 and GPIO38 carry I2C on P4X.

Boot output and session identity report `console=usb-serial-jtag baud=0`.
Check that `target=esp32p4` pairs with `board_profile=p4x` or
`target=esp32s31` with `board_profile=s31`. In the session reply, also check
`port_mirror=mirrored` and `backend=dp8382x_basic` or `backend=dp8382x_owner`.
See [console service](../../docs/cli.md#console-service)
for loss counters and the limits of USB connection detection.

The examples share the same owner-routed [CLI](../../docs/cli.md). On a
qualified already-running image, `session <nonce>` identifies the firmware and
console. Cached queries issue no MDIO. Live operations and maintenance use
the same controller ownership and finite admission as application requests.
The [console runner](../../docs/hil-runner.md) documents offline replay,
explicit serial attachment, and independent restoration evidence. Its Python
tools live in the development checkout.

See the [native guide](../../docs/esp-idf.md) for SDK requirements, timing
limits and retained installed resources. For a simulation that needs only
ordinary C++ tools, see the [portable owner](../portable/basic/README.md).
