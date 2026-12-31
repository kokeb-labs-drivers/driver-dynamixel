// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file set_baud_rate_wrong_parameters.cpp
 * @brief Must NOT compile: a `SetBaudRate` hook with the wrong parameters is a mistake, not "no
 * hook" (handbook KB-CPP20-007).
 *
 * EXPECT: SetBaudRate hook must be
 */
#include <cstddef>
#include <cstdint>

#include "dynamixel.hpp"

class WrongHookPort : public dynamixel::UartInterface<WrongHookPort> {
public:
  bool EnsureInitialized() noexcept {
    return true;
  }
  bool Write(const uint8_t* data, std::size_t len) noexcept {
    static_cast<void>(data);
    return len > 0U;
  }
  std::size_t Read(uint8_t* data, std::size_t len, uint32_t timeout_ms) noexcept {
    static_cast<void>(data);
    static_cast<void>(timeout_ms);
    return len;
  }
  bool FlushInput() noexcept {
    return true;
  }
  void DelayUs(uint32_t us) noexcept {
    static_cast<void>(us);
  }
  bool SetBaudRate() noexcept {
    return true;
  }
};

int main() {
  WrongHookPort port;
  dynamixel::DYNAMIXEL<WrongHookPort> servos(port);
  return static_cast<int>(servos.EnsureInitialized().error);
}
