#pragma once

#include <DP8382x/Config.h>
#include <array>
#include <mutex>

namespace example {

// Only the application scheduler advances time between callbacks. A launched
// frame costs one simulated microsecond. No wall-clock or hardware claim.
struct Controller {
  uint64_t nowUs{0};
  std::mutex transaction;
};

class Endpoint {
public:
  Endpoint(Controller& controller, uint8_t address, uint16_t strapWord);
  DP8382x::Config config() noexcept;
  void loseNextAdvertisementAck() noexcept { _loseAck = true; }

private:
  static uint64_t now(void* context) noexcept;
  static DP8382x::BatchResult execute(void* context, const DP8382x::MdioBatch& batch,
                                      const DP8382x::IoBudget& budget) noexcept;
  uint16_t* selectedWord(uint8_t reg, bool writing) noexcept;

  Controller& _controller;
  uint8_t _address;
  std::array<uint16_t, 32> _direct{};
  uint16_t _selector{0};
  uint16_t _offset{0};
  uint16_t _strap1;
  uint16_t _strap2{0};
  uint16_t _vod{0x8400};
  bool _loseAck{false};
};

} // namespace example
