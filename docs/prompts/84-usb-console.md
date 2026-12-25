# 84 — Run the example console on USB Serial/JTAG

**Goal.** Let both ESP-IDF examples use the chip's USB Serial/JTAG port as their
console. The current ESP32-P4X board needs it.

**Needs** prompt 81. Follow the [queue and verification rules](README.md#run-the-queue).

**Resume at review.** The USB implementation is checkpointed at `7334abb`.
Review the full change from `87263c68d982d9abb639926a945a87d34ecd2d75`.
Verify both console builds and the committed archive before acceptance.

Read the [CLI](../cli.md), the [runner guide](../hil-runner.md) and the
[example guide](../../examples/esp_idf/README.md) first.

## Known facts

- On the current P4X board, GPIO37 and GPIO38 are the I2C bus. They are also the
  UART0 default pins, so an example image with a UART0 console would drive that bus
  even with the board gate closed. Console and download use USB Serial/JTAG on
  GPIO24 and GPIO25.
- The S31 board has USB Serial/JTAG on GPIO33 and GPIO34. UART0 is on GPIO58 and
  GPIO59 at its expansion header.
- At the original base, `Dp8382xUartConsole.cpp` was the only console backend
  and both examples reported `uart0`.
- The [hardware test runner](../../tools/dp8382x_hil_runner.py) already accepts
  `usb-serial-jtag` with baud 0. Exercise it with offline inputs only.

## Work

1. Read the USB Serial/JTAG driver and console code of the pinned SDK first. Record
   which calls can block, what they return with a full buffer, and what the SDK can
   really tell about the host. In v6.1.1 the connection check uses USB frames from the
   host, so it can report a connection while no program has the port open.
2. Add a USB Serial/JTAG backend with the behavior of the UART backend: bounded
   non-blocking output, strict line input, error and overflow reporting, and the
   same log handling. Share the common part instead of copying it.
3. Define what happens without a connected host, with a host that stops reading and
   after a reconnect. The console must never block the PHY owner. Count dropped output,
   discard an incomplete input line after a gap, and report a disconnect only when the
   SDK proves it. If the console cannot start, free what it created and leave the
   normal log output in place.
4. Select one backend from the console setting in `sdkconfig`. Any other setting
   fails to compile with a clear message. Report the selected console and its baud
   value in the boot identity. UART0 stays the default until prompt 85 selects the
   console per board.
5. Update the places that know only the UART file or name: the compile-unit check in
   `tools/check_package.py`, `test/esp_idf/CMakeLists.txt`, the example guides and
   the runner guide.

## Acceptance

- The host tests of the UART console also run against the USB backend, with fakes for
  a missing host, a stalled host, a reconnect in the middle of a line, an overrun
  and a failed start.
- `basic` and `owner` link for `esp32p4` with each console. Use isolated build
  directories and `SDKCONFIG` files with the board gates closed. Verify the
  effective selection and that only the selected example backend is linked.
  Keep UART0 builds off the P4X board.
- The runner's offline tests pass for both console names.
- All CI jobs pass on the pushed commit.
