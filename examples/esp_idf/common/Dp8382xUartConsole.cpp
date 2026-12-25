/// @file Dp8382xUartConsole.cpp
/// @brief Pinned ESP-IDF UART0 pump. It never accesses application or PHY state.
#include "Dp8382xConsoleBackend.h"
#include "driver/uart.h"
#include "driver/uart_select.h"
#include "esp_attr.h"
#include "freertos/queue.h"
#include "sdkconfig.h"
#include "soc/uart_reg.h"
#include <atomic>

namespace DP8382x::Cli::console_backend {
namespace {
constexpr uart_port_t PORT = UART_NUM_0;
constexpr int RX_BYTES = 1024;
constexpr unsigned EVENT_COUNT = 16;
QueueHandle_t events{nullptr};
// The driver calls its error notification before attempting the event queue.
// The callback can run with the flash cache unavailable.
DRAM_ATTR std::atomic<uint32_t> receiveError{0};
static_assert(std::atomic<uint32_t>::is_always_lock_free, "UART ISR error latch must be lock-free");

void IRAM_ATTR notifyUart(uart_port_t port, uart_select_notif_t reason, BaseType_t*) {
  if (port == PORT && reason == UART_SELECT_ERROR_NOTIF) {
    receiveError.store(1U, std::memory_order_relaxed);
  }
}

bool inputGap() {
  bool lost = false;
  unsigned drained = 0;
  for (; drained < EVENT_COUNT; ++drained) {
    uart_event_t event{};
    if (xQueueReceive(events, &event, 0) != pdTRUE) break;
    lost |= event.type == UART_FIFO_OVF || event.type == UART_BUFFER_FULL ||
        event.type == UART_FRAME_ERR || event.type == UART_PARITY_ERR || event.type == UART_BREAK;
  }
  // Only this pump removes events. A full queue must leave at least capacity
  // events to drain, even if the ISR filled it after the drain started.
  const auto notified = receiveError.exchange(0U, std::memory_order_relaxed);
  return lost || drained == EVENT_COUNT || notified != 0U;
}

} // namespace

std::size_t transmit(void*, const char* bytes, std::size_t length) {
  // This pump is the sole caller of the installed driver's TX path. The
  // pinned SDK briefly takes its private TX mutex, then accepts FIFO space.
  const auto written = uart_tx_chars(PORT, bytes, static_cast<uint32_t>(length));
  return written > 0 ? static_cast<std::size_t>(written) : 0;
}

std::size_t receive(NativeConsole& queues, Input& bytes) {
  bool lost = inputGap();
  const int count = lost ? 0 : uart_read_bytes(PORT, bytes.data(), bytes.size(), 0);
  // Check after reading too. A gap makes the just-read bytes unauditable.
  lost = inputGap() || lost || count < 0;
  if (!lost) return static_cast<std::size_t>(count);
  (void)uart_flush_input(PORT);
  queues.noteInputLoss(count > 0 ? static_cast<uint32_t>(count) : 1U);
  return 0;
}

void uninstall() {
  (void)uart_driver_delete(PORT);
  events = nullptr;
}

esp_err_t install() {
  if (events) return ESP_ERR_INVALID_STATE;
  auto status = uart_driver_install(PORT, RX_BYTES, 0, EVENT_COUNT, &events, 0);
  if (status != ESP_OK) {
    // The SDK may publish the queue before rolling back a failed install.
    events = nullptr;
    return status;
  }
  receiveError.store(0U, std::memory_order_relaxed);
  // This example owns UART0 and does not install the UART VFS driver or
  // register select() users. The SDK protects callback invocation with this lock.
  auto* const selectLock = uart_get_selectlock();
  portENTER_CRITICAL(selectLock);
  uart_set_select_notif_callback(PORT, notifyUart);
  portEXIT_CRITICAL(selectLock);
  // The pinned driver's default interrupt mask omits frame errors.
  status = uart_enable_intr_mask(PORT, UART_FRM_ERR_INT_ENA_M);
  if (status != ESP_OK) uninstall();
  return status;
}
} // namespace DP8382x::Cli::console_backend
