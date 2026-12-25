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
