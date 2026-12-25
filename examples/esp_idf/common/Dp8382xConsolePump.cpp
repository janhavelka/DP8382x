/// @file Dp8382xConsolePump.cpp
/// @brief One boot-long I/O task and log hook for either primary console.
#include "Dp8382xConsoleBackend.h"
#include "esp_log.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include <atomic>

#if !CONFIG_LOG_VERSION_1 || !CONFIG_ESP_CONSOLE_SECONDARY_NONE || \
    (CONFIG_ESP_CONSOLE_UART_DEFAULT + CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG != 1)
#error "Select primary UART0 (default pins) or USB Serial/JTAG, no secondary console and ESP log V1"
#endif

namespace DP8382x::Cli {
namespace {
std::atomic<NativeConsole*> logQueues{nullptr};

int logVprintf(const char* format, std::va_list args) {
  auto* queues = logQueues.load(std::memory_order_acquire);
  return queues ? queues->vprintf(format, args) : 0;
}

void pump(void* context) {
  auto& queues = *static_cast<NativeConsole*>(context);
  console_backend::Input bytes{};
  for (;;) {
    const auto count = console_backend::receive(queues, bytes);
    if (count) queues.offerInput({bytes.data(), count});
    queues.drain(nullptr, console_backend::transmit);
    vTaskDelay(1);
  }
}
} // namespace

void setConsoleIdentity(Identity& identity) {
#if CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
  identity.console = "usb-serial-jtag";
  identity.baud = 0;
#else
  identity.console = "uart0";
  identity.baud = CONFIG_ESP_CONSOLE_UART_BAUDRATE;
#endif
}

esp_err_t startConsole(NativeConsole& queues) {
  if (logQueues.load(std::memory_order_acquire)) return ESP_ERR_INVALID_STATE;
  const auto status = console_backend::install();
  if (status != ESP_OK) return status;
  if (xTaskCreate(pump, "dp8382x-console", 4096, &queues, 1, nullptr) != pdPASS) {
    console_backend::uninstall();
    return ESP_ERR_NO_MEM;
  }
  logQueues.store(&queues, std::memory_order_release);
  esp_log_set_vprintf(logVprintf);
  return ESP_OK;
}
} // namespace DP8382x::Cli
