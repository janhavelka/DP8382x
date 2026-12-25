#pragma once
// Each host executable runs the real pump with one fake SDK transport.
#include "../../support/Check.h"
#include "freertos/task.h"
#define pdPASS pdTRUE
BaseType_t xTaskCreate(TaskFunction_t task, const char*, uint32_t, void* context,
                       UBaseType_t, TaskHandle_t*);

#include "../../../examples/esp_idf/common/Dp8382xConsolePump.cpp"

#include <algorithm>
#include <cstring>
#include <string>
#include <utility>

namespace {
struct TurnComplete {};
std::string input, output;
TaskFunction_t pumpTask{nullptr};
void* pumpContext{nullptr};
vprintf_like_t logHook{nullptr};
unsigned deleteCalls{0}, logInstalls{0}, writesAttempted{0};
bool failTask{false}, failInstall{false}, stalled{false};

int logLine(const char* format, ...) {
  std::va_list args;
  va_start(args, format);
  const int count = logHook(format, args);
  va_end(args);
  return count;
}

int acceptWrite(const char* bytes, std::size_t count) {
  ++writesAttempted;
  if (stalled) return 0;
  output.append(bytes, count);
  return static_cast<int>(count);
}

void pumpTurn(std::string bytes) {
  input += bytes;
  CHECK(pumpTask != nullptr);
  try {
    pumpTask(pumpContext);
  } catch (const TurnComplete&) {
    return;
  }
  CHECK(false);
}

using namespace DP8382x;
using namespace DP8382x::Cli;
struct Fixture {
  NativeConsole queues;
  Processor cli;
  unsigned writes{0};
  uint32_t lastValue{0};

  Fixture() {
    Identity identity;
    identity.boot = 47;
    setConsoleIdentity(identity);
    CHECK(cli.setup({this, write, cache, clock, execute}, identity));
  }

  static std::size_t write(void* context, const char* bytes, std::size_t size) {
    return static_cast<Fixture*>(context)->queues.write(bytes, size);
  }
  static Status cache(void*, SnapshotKind, CachedSnapshot&) { return Status::Ok(); }
  static uint64_t clock(void*) { return 1; }
  static Status execute(void* context, const Request& request, Receipt&) {
    auto& fixture = *static_cast<Fixture*>(context);
    CHECK(request.action == Action::WRITE_C22 && request.address == 24);
    ++fixture.writes;
    fixture.lastValue = request.value;
    return Status::Ok();
  }

  void turn(std::string bytes) {
    pumpTurn(std::move(bytes));
    queues.service(cli);
  }
};
} // namespace

BaseType_t xTaskCreate(TaskFunction_t task, const char*, uint32_t, void* context,
                       UBaseType_t, TaskHandle_t*) {
  if (failTask) return pdFALSE;
  pumpTask = task;
  pumpContext = context;
  return pdPASS;
}

extern "C" void vTaskDelay(TickType_t ticks) {
  CHECK(ticks == 1);
  throw TurnComplete{};
}

extern "C" vprintf_like_t esp_log_set_vprintf(vprintf_like_t callback) {
  CHECK(callback);
  logHook = callback;
  ++logInstalls;
  return nullptr;
}

static void startup() {
  Fixture fixture;
  failInstall = true;
  CHECK(startConsole(fixture.queues) == ESP_FAIL);
  CHECK(!pumpTask && !logHook && deleteCalls == 0);
  failInstall = false;
  failTask = true;
  CHECK(startConsole(fixture.queues) == ESP_ERR_NO_MEM);
  CHECK(!pumpTask && !logHook && deleteCalls == 1);
  failTask = false;
  CHECK(startConsole(fixture.queues) == ESP_OK);
  CHECK(startConsole(fixture.queues) == ESP_ERR_INVALID_STATE);
  CHECK(pumpTask && logInstalls == 1 && deleteCalls == 1);
}

static void traffic() {
  Fixture fixture;
  CHECK(startConsole(fixture.queues) == ESP_OK);
  stalled = true;
  fixture.turn("session abc\r");
  fixture.turn("\nregisters write c22 24 0x1\0012\n");
  CHECK(fixture.writes == 0);
  fixture.turn("registers write c22 24 0x12\n");
  CHECK(fixture.writes == 1 && fixture.lastValue == 0x12);
  for (unsigned i = 0; i < 10; ++i) logLine("test %u\n", i);
  CHECK(fixture.queues.stats().droppedLogs == 2);
  CHECK(fixture.queues.stats().stalledWrites && output.empty() && writesAttempted);
  stalled = false;
  for (unsigned i = 0; i < 40; ++i) fixture.turn("");
  CHECK(output.find("nonce=abc") != std::string::npos);
#if CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
  CHECK(output.find("console=usb-serial-jtag baud=0") != std::string::npos);
  CHECK(output.find("frames lost") == std::string::npos);
#else
  CHECK(output.find("console=uart0 baud=57600") != std::string::npos);
#endif
  CHECK(output.find("[log] test 7\r\n") != std::string::npos);
  CHECK(!fixture.queues.stats().queuedOutput && !fixture.queues.stats().queuedLogs);

  // Hold the owner back while the pump fills the input ring. Backspaces
  // on an empty line pad the stream without triggering a line-length error.
  const std::string prefix = "registers write c22 24 0x";
  std::string burst = prefix + "10\n";
  burst.resize(NativeConsole::INPUT_CAPACITY - prefix.size(), '\b');
  burst += prefix;
  for (std::size_t offset = 0; offset < burst.size(); offset += 128) {
    pumpTurn(burst.substr(offset, 128));
  }
  pumpTurn("1");
  CHECK(fixture.queues.stats().queuedInput == NativeConsole::INPUT_CAPACITY);
  CHECK(fixture.queues.stats().inputGaps == 1 && fixture.queues.stats().droppedInput == 1);
  for (unsigned i = 0; i < 8; ++i) fixture.turn("");
  CHECK(fixture.writes == 2 && fixture.lastValue == 0x10);
  fixture.turn("2\n"); // Losing the '1' must not turn a write of 0x12 into 0x2.
  CHECK(fixture.writes == 2);
  fixture.turn(prefix + "80\n");
  CHECK(fixture.writes == 3 && fixture.lastValue == 0x80);
  for (unsigned i = 0; i < 20; ++i) fixture.turn("");
  CHECK(output.find("reason=input_loss") != std::string::npos);
}
