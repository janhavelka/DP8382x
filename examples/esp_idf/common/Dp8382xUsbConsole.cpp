/// @file Dp8382xUsbConsole.cpp
/// @brief ESP-IDF v6.1.1 USB Serial/JTAG pump. One reader and one writer.
#include "Dp8382xConsoleBackend.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_select.h"

namespace DP8382x::Cli::console_backend {
namespace {
constexpr uint32_t RX_BYTES = 1024;
constexpr uint32_t PACKET_BYTES = 64;
bool connected = false;
bool partialLine = false;
bool discarding = false;
} // namespace

esp_err_t install() {
  usb_serial_jtag_driver_config_t config{};
  config.rx_buffer_size = RX_BYTES;
  config.tx_buffer_size = 512;
  return usb_serial_jtag_driver_install(&config);
}

void uninstall() {
  (void)usb_serial_jtag_driver_uninstall();
}

std::size_t receive(NativeConsole& queues, Input& bytes) {
  const bool before = usb_serial_jtag_is_connected();
  const int count = usb_serial_jtag_read_bytes(bytes.data(), bytes.size(), 0);
  const auto pending = usb_serial_jtag_get_read_bytes_available();
  const bool after = usb_serial_jtag_is_connected();
  const bool gap = !before || !after;
  if (connected && gap) queues.log("USB Serial/JTAG host frames lost");
  connected = after;

  // The ISR silently drops a packet that cannot fit. Only this task removes
  // bytes. Adding this read back to the remaining depth bounds occupancy
  // even for packets arriving while the read holds storage in the ring.
  const auto size = count > 0 ? static_cast<std::size_t>(count) : 0U;
  if (discarding || gap || count < 0 || pending + size > RX_BYTES - PACKET_BYTES) {
    // Drain suspect driver data over bounded turns. A delimiter in that
    // backlog cannot safely end the owner's discard interval.
    if (size || partialLine || count < 0 || pending) queues.noteInputLoss(size ? size : 1U);
    discarding = pending != 0 || count < 0;
    partialLine = false;
    return 0;
  }
  if (size) partialLine = bytes[size - 1] != '\r' && bytes[size - 1] != '\n';
  return size;
}

std::size_t transmit(void*, const char* bytes, std::size_t size) {
  if (!connected) return 0;
  const auto written = usb_serial_jtag_write_bytes(bytes, size, 0);
  return written > 0 ? static_cast<std::size_t>(written) : 0U;
}
} // namespace DP8382x::Cli::console_backend
