#include "SimulatedMdio.h"
#include <DP8382x/CommandTable.h>

namespace example {
using namespace DP8382x;

Endpoint::Endpoint(Controller& controller, uint8_t address, uint16_t strapWord)
    : _controller(controller), _address(address), _strap1(strapWord) {
  _direct[cmd::REG_PHYIDR1] = 0x2000;
  _direct[cmd::REG_PHYIDR2] = 0xA131; // Scripted DP83826 enhanced, revision 1.
  _direct[cmd::REG_BMCR] = 0x3100;
  _direct[cmd::REG_ANAR] = 0x01E1;
  _direct[cmd::REG_PHYCR] = 0x8000;
  // BMSR and PHYSTS both report link down throughout this demonstration.
}

Config Endpoint::config() noexcept {
  Config config;
  config.variant = Variant::DP83826I;
  config.phyAddress = _address;
  config.interface = MacInterface::RMII;
  config.transport = {this, execute, now, {1, 1, 1}};
  return config;
}

uint64_t Endpoint::now(void* context) noexcept {
  return static_cast<Endpoint*>(context)->_controller.nowUs;
}

uint16_t* Endpoint::selectedWord(uint8_t reg, bool writing) noexcept {
  if (reg == cmd::REG_REGCR) return &_selector;
  if (reg != cmd::REG_ADDAR) return &_direct[reg]; // Core supplies a five-bit address.
  if (_selector == 0x001F) return &_offset;
  if (_selector != 0x401F) return nullptr;
  if (_offset == cmd::REG_VOD_CFG3) return &_vod;
  if (!writing && _offset == cmd::REG_SOR1) return &_strap1;
  if (!writing && _offset == cmd::REG_SOR2) return &_strap2;
  return nullptr;
}

BatchResult Endpoint::execute(void* context, const MdioBatch& batch,
                              const IoBudget& budget) noexcept {
  auto& endpoint = *static_cast<Endpoint*>(context);
  auto& bus = endpoint._controller;
  BatchResult result;
  // Synchronous host model: no in-flight work survives a return. RAII releases
  // the one controller lock even after a prerequisite or acknowledgement fails.
  result.releaseStatus = Status::Ok();
  result.controllerReusable = true;
  std::unique_lock<std::mutex> lock(bus.transaction, std::try_to_lock);
  if (!lock.owns_lock()) {
    result.status = Status::Error(Err::BUSY, "Controller occupied",
                                  static_cast<int32_t>(BusyDetail::OWNER_ADMISSION));
    return result;
  }
  if (batch.phyAddress != endpoint._address) {
    result.status = Status::Error(Err::MDIO_ERROR, "Wrong simulated endpoint");
    return result;
  }
  if (bus.nowUs >= budget.deadlineUs) {
    result.status = Status::Error(Err::OPERATION_TIMEOUT, "Simulated deadline reached",
                                  static_cast<int32_t>(TimeoutDetail::DEADLINE));
    return result;
  }
  if (batch.frameCount > budget.maxFrames) {
    result.status = Status::Error(Err::OPERATION_TIMEOUT, "Insufficient frame budget",
                                  static_cast<int32_t>(TimeoutDetail::FRAME_BUDGET));
    return result;
  }
  if (budget.deadlineUs - bus.nowUs <= batch.frameCount) {
    result.status = Status::Error(Err::OPERATION_TIMEOUT, "Simulated batch cannot finish before deadline",
                                  static_cast<int32_t>(TimeoutDetail::BOUND_ADMISSION));
    return result;
  }
  for (uint8_t i = 0; i < batch.frameCount; ++i) {
    const auto& frame = batch.frames[i];
    auto& receipt = result.frames[i];
    uint16_t value = frame.value;
    if (frame.readIndex != NO_READ_INDEX) {
      // The public batch contract refers to an earlier successful read.
      const auto sampled = result.frames[frame.readIndex].value;
      if (!frame.acceptsRead(sampled)) {
        result.status = Status::Error(Err::CONFIG_MISMATCH, "Register prerequisite failed");
        return result;
      }
      value = static_cast<uint16_t>((sampled & frame.preserveMask) | frame.value);
    }
    const bool writing = frame.kind == FrameKind::WRITE;
    auto* word = endpoint.selectedWord(frame.registerAddress, writing);
    receipt.attempted = true;
    ++bus.nowUs;
    if (!word) {
      result.status = Status::Error(Err::MDIO_ERROR, "Unscripted MMD word");
      return result;
    }
    if (writing) {
      // In this script the autonegotiation restart strobe clears immediately.
      *word = frame.registerAddress == cmd::REG_BMCR ? static_cast<uint16_t>(value & 0xFDFFU) : value;
      if (frame.registerAddress == cmd::REG_ANAR && endpoint._loseAck) {
        endpoint._loseAck = false;
        receipt.effectPossible = true; // Applied locally, completion unknown to the caller.
        result.status = Status::Error(Err::MDIO_TIMEOUT, "Advertisement acknowledgement lost", -37);
        return result;
      }
    } else {
      receipt.value = *word;
      receipt.valueValid = true;
    }
    receipt.completed = true;
    receipt.timeValid = true;
    receipt.completedAtUs = bus.nowUs;
  }
  result.status = Status::Ok();
  return result;
}

} // namespace example
