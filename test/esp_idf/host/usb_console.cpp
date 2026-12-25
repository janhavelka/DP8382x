#include "ConsoleFixture.h"
#include "../../../examples/esp_idf/common/Dp8382xUsbConsole.cpp"

namespace {
bool installed{false}, hostFrames{true}, disconnectOnRead{false}, readError{false};
}

extern "C" esp_err_t usb_serial_jtag_driver_install(usb_serial_jtag_driver_config_t* config) {
  CHECK(!installed && config->rx_buffer_size == 1024 && config->tx_buffer_size >= 256);
  if (failInstall) return ESP_FAIL;
  installed = true;
  return ESP_OK;
}

extern "C" esp_err_t usb_serial_jtag_driver_uninstall() {
  CHECK(installed);
  installed = false;
  ++deleteCalls;
  return ESP_OK;
}

extern "C" bool usb_serial_jtag_is_connected() { return hostFrames; }
extern "C" size_t usb_serial_jtag_get_read_bytes_available() { return input.size(); }

extern "C" int usb_serial_jtag_read_bytes(void* bytes, uint32_t size, uint32_t wait) {
  CHECK(installed && wait == 0 && size <= 128);
  if (readError) return -1;
  const auto count = std::min<std::size_t>(size, input.size());
  std::memcpy(bytes, input.data(), count);
  input.erase(0, count);
  if (disconnectOnRead) hostFrames = false;
  return static_cast<int>(count);
}

extern "C" int usb_serial_jtag_write_bytes(const void* bytes, size_t size, uint32_t wait) {
  CHECK(installed && hostFrames && size <= 256 && wait == 0);
  return acceptWrite(static_cast<const char*>(bytes), size);
}

static void reconnect() {
  Fixture fixture;
  hostFrames = false;
  CHECK(startConsole(fixture.queues) == ESP_OK);
  for (unsigned i = 0; i < 20; ++i) fixture.turn("");
  CHECK(!writesAttempted && fixture.queues.stats().stalledWrites && !fixture.queues.stats().inputGaps);
  hostFrames = true;
  fixture.turn("registers write c22 24 0x");
  hostFrames = false;
  fixture.turn("");
  fixture.turn("");
  CHECK(fixture.queues.stats().inputGaps == 1);
  hostFrames = true;
  fixture.turn("2\n");
  CHECK(!fixture.writes);
  fixture.turn("registers write c22 24 0x");
  disconnectOnRead = true;
  fixture.turn("2\n");
  CHECK(!fixture.writes && fixture.queues.stats().inputGaps == 2);
  disconnectOnRead = false;
  hostFrames = true;
  fixture.turn("\nregisters write c22 24 0x12\n");
  CHECK(fixture.writes == 1 && fixture.lastValue == 0x12);
  for (unsigned i = 0; i < 20; ++i) fixture.turn("");
  CHECK(output.find("host frames lost") != std::string::npos);
  // A complete stale request received while absent cannot be replayed.
  hostFrames = false;
  fixture.turn("registers write c22 24 2\n");
  hostFrames = true;
  fixture.turn("registers write c22 24 2\n");
  CHECK(fixture.writes == 1);
  fixture.turn("registers write c22 24 2\n");
  CHECK(fixture.writes == 2 && fixture.lastValue == 2);
}

static void errorLatch() {
  Fixture fixture;
  CHECK(startConsole(fixture.queues) == ESP_OK);
  fixture.turn("registers write c22 24 0x");
  // Adding a full packet is still safe at exactly 960 of 1024 bytes.
  fixture.turn("12\n" + std::string(957, ' '));
  CHECK(fixture.writes == 1 && fixture.lastValue == 0x12 && !fixture.queues.stats().inputGaps);
  for (unsigned i = 0; i < 7; ++i) fixture.turn("");
  fixture.turn("\nregisters write c22 24 0x");
  // A 64-byte packet would no longer fit. The depth after reading
  // 128 bytes alone would hide the possible overrun.
  std::string backlog = "2\nregisters write c22 24 2\n";
  // Even a full command after a delimiter in a later read is suspect.
  backlog.resize(128, '\n');
  backlog += "\nregisters write c22 24 16\n";
  backlog.resize(961, '\n');
  fixture.turn(backlog);
  CHECK(fixture.queues.stats().inputGaps == 1 && input.size() == 833);
  for (unsigned i = 0; i < 7; ++i) fixture.turn("");
  CHECK(input.empty() && fixture.queues.stats().droppedInput == 961);
  fixture.turn("registers write c22 24 2\n");
  CHECK(fixture.writes == 1);
  fixture.turn("registers write c22 24 0x");
  readError = true;
  fixture.turn("2\n");
  readError = false;
  fixture.turn("");
  CHECK(fixture.writes == 1);
  fixture.turn("\nregisters write c22 24 0x12\n");
  CHECK(fixture.writes == 2 && fixture.lastValue == 0x12);
}

int main(int argc, char** argv) {
  const test::Suite suites[] = {{"startup", startup}, {"traffic", traffic}, {"error_latch", errorLatch},
                                {"reconnect", reconnect}};
  return test::runSuites(argc, argv, suites);
}
