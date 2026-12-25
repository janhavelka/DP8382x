# ESP-IDF examples

Build either ESP32-P4 application on Windows from the repository root with the
pinned [side-by-side ESP-IDF v6.1.1 setup](../../scripts/README.md#esp-idf-builds).
The wrapper uses `C:\esp\idf.ps1` and the SDK checkout at `C:\esp\v6.1.1\esp-idf`.
Start each build in its own empty directory with the configuration stored there.

```bat
scripts\idf.cmd -C examples/esp_idf/basic -B C:\esp\build\dp8382x-basic -D IDF_TARGET=esp32p4 -D SDKCONFIG=C:/esp/build/dp8382x-basic/sdkconfig build
scripts\idf.cmd -C examples/esp_idf/owner -B C:\esp\build\dp8382x-owner -D IDF_TARGET=esp32p4 -D SDKCONFIG=C:/esp/build/dp8382x-owner/sdkconfig build
```

- [Ordinary Ethernet and IP](basic/README.md) uses the MAC, native PHY owner
  and `esp_netif` DHCP. It reports cached PHY, link and IP state and runs
  a finite stop/start cycle when the board is enabled.
- [Raw frame owner](owner/README.md) requires fresh 100/full link evidence
  before admitting a frame session. It uses bounded queues and keeps test
  transmission disabled by default. An EtherCAT application owns its master,
  scheduling and servo behavior. [Frame ownership](../../docs/ethercat-integration.md)

With a fresh configuration, both builds leave the PHY board gate closed.
Supply the verified MAC pin map, PHY reset and address, interface, clock direction and
frequency, and application timing bounds for the actual assembly before board
admission. These commands produce images without flashing. The saved first-board
map and supply require the checks in the [board guide](basic/README.md#board-gate-and-wiring).

## Console selection

**Keep the default UART0 images off the current P4X board.** UART0 drives
GPIO37 and GPIO38, which carry I2C on P4X. Closing the PHY gate leaves
the console active. P4X uses USB Serial/JTAG on GPIO24 and GPIO25. The
examples still carry an older Ethernet pin map. Keep both board gates closed.

Both applications default to `CONFIG_ESP_CONSOLE_UART_DEFAULT=y` at 115200
baud, 8N1. To build for USB Serial/JTAG from PowerShell, use a fresh output
directory for each application and change just the console in its defaults.

```powershell
foreach ($app in 'basic','owner') {
    $project = "examples/esp_idf/$app"
    $out = "C:/esp/build/dp8382x-$app-usb"
    Get-Content "$project/sdkconfig.defaults" |
        ForEach-Object { $_ -replace 'CONFIG_ESP_CONSOLE_UART_DEFAULT=y','CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y' } |
        Where-Object { $_ -notmatch 'UART_BAUDRATE' } |
        Set-Content -Encoding ascii "$out.defaults"
    .\scripts\idf.cmd -C $project -B $out -D IDF_TARGET=esp32p4 -D SDKCONFIG="$out/sdkconfig" -D SDKCONFIG_DEFAULTS="$out.defaults" build
    if ($LASTEXITCODE) { throw "$app USB build failed" }
}
```

Check the effective `sdkconfig` for exactly one of those primary options,
`CONFIG_ESP_CONSOLE_SECONDARY_NONE=y`, `CONFIG_LOG_VERSION_1=y` and a disabled
`CONFIG_DP8382X_BOARD_READY`. Other console choices fail the build.
`ConsoleSources.cmake` links the shared CLI and pump with either
`Dp8382xUartConsole.cpp` or `Dp8382xUsbConsole.cpp`. Boot and session identity
report `console=uart0` with the configured baud or `console=usb-serial-jtag baud=0`.
See [console service](../../docs/cli.md#console-service) for loss counters,
input recovery and the limits of USB connection detection.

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
