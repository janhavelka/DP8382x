/// @file Dp8382xConsoleBackend.h
/// @brief Private boundary implemented by exactly one example transport.
#pragma once

#include "Dp8382xExampleConsole.h"
#include <array>

namespace DP8382x::Cli::console_backend {
using Input = std::array<char, Processor::FEED_BYTES>;

/// Install on the startup task. Release any partial acquisition on failure.
esp_err_t install();
/// Undo a successful install on that same task if the pump could not start.
void uninstall();
/// Pump only. Return a trusted prefix length or report an ordered gap and return zero.
std::size_t receive(NativeConsole& queues, Input& bytes);
/// Pump only. Accept up to size bytes without waiting for the host.
std::size_t transmit(void*, const char* bytes, std::size_t size);
} // namespace DP8382x::Cli::console_backend
