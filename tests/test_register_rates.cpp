// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file test_register_rates.cpp
 * @brief The Baud Rate register of each family's scheme, the electrical limits of the bus, the
 * error codes the shared set fixes, and the protocol 1.0 edges of the multi-device calls.
 */
#include <array>
#include <cstdint>
#include <vector>

#include "boundary_support.hpp"
#include "rig.hpp"

using namespace dynamixel;
using namespace rig;

TEST_CASE("the table baud scheme maps register values 0 to 7 to the e-Manual's rates") {
  const std::array<uint32_t, 8> rates = {9'600,     57'600,    115'200,   1'000'000,
                                         2'000'000, 3'000'000, 4'000'000, 4'500'000};
  for (std::size_t i = 0U; i < rates.size(); ++i) {
    const auto value = static_cast<uint8_t>(i);
    CHECK_EQ(BaudRateOf(Family::X430, value), rates[i]);
    uint8_t back = 0xFFU;
    CHECK(BaudValueFor(Family::X430, rates[i], back));
    CHECK_EQ(back, value);
  }
  CHECK_EQ(BaudRateOf(Family::X430, 8), 0U);
  uint8_t untouched = 0x5AU;
  CHECK(!BaudValueFor(Family::X430, 4'500'001, untouched));
  CHECK_EQ(untouched, 0x5AU);
}

TEST_CASE("the divider baud scheme is 2 000 000 / (n + 1) for n 0 to 254") {
  CHECK_EQ(BaudRateOf(Family::AxRxDx, 0), 2'000'000U);
  CHECK_EQ(BaudRateOf(Family::AxRxDx, 1), 1'000'000U);
  CHECK_EQ(BaudRateOf(Family::AxRxDx, 254), 7'843U);
  CHECK_EQ(BaudRateOf(Family::AxRxDx, 255), 0U);
  uint8_t value = 0U;
  CHECK(BaudValueFor(Family::AxRxDx, 7'843, value));
  CHECK_EQ(value, 254U);
  CHECK(!BaudValueFor(Family::AxRxDx, 7'812, value)); // n = 255 is not a register value
}

TEST_CASE("the bus requirements and limits are the e-Manual's") {
  CHECK_EQ(kMinBaud, 9'600U);
  CHECK_EQ(kMaxBaud, 10'500'000U);
  CHECK_EQ(kMaxBaudRate, 4'500'000U);
  CHECK_EQ(kTurnaroundUs, 500U);
  CHECK_EQ(kMaxTurnaroundUs, 508U);
  CHECK_EQ(kInstructionByteGapMaxUsV2, 1500U);
  CHECK_EQ(kInstructionByteGapMaxUsV1, 100'000U);
  CHECK_EQ(kMinTimeoutUs, 100U);
  CHECK_EQ(static_cast<uint32_t>(Error::LineFault), 19U);
  CHECK_EQ(static_cast<uint32_t>(Error::NotPermitted), 22U);
}

TEST_CASE("a reply record starts as a timeout that names nothing") {
  const DeviceReply r{};
  CHECK(r.id == 0U && r.error_byte == 0U && !r.alert && r.result == Error::Timeout);
  const ReplyInfo info{};
  CHECK(!info.alert && !info.rejected);
  const PingInfo ping{};
  CHECK(ping.id == 0U && ping.model == 0U && ping.firmware == 0U);
  const ServoRef servo{};
  CHECK_EQ(servo.id, 1U);
  const BulkReadItem item{};
  CHECK(item.id == 0U && item.address == 0U && item.length == 0U);
  const BulkWriteItem write{};
  CHECK(write.id == 0U && write.address == 0U && write.data.empty());
  const Feedback f{};
  CHECK(f.position == 0 && f.velocity == 0 && f.effort == 0 && f.voltage_dv == 0U &&
        f.temperature_c == 0U);
}

TEST_CASE("protocol 1.0 refuses an address above 255 and a Sync Write above 250 bytes") {
  V1Rig r;
  std::array<uint8_t, 2> two{};
  const int before = r.bus.writes;
  CHECK(r.drv.Read(1, 256, two).error == Error::InvalidArgument);
  std::array<uint8_t, 254> big{};
  CHECK(r.drv.Read(1, 0, big).error == Error::InvalidArgument);
  const std::array<uint8_t, 1> id{1};
  std::array<uint8_t, 251> data{};
  CHECK(r.drv.SyncWrite(30, 251, id, data).error == Error::InvalidArgument);
  CHECK(r.drv.SyncWrite(256, 2, id, two).error == Error::InvalidArgument);
  CHECK_EQ(r.bus.writes, before);
  CHECK(r.drv.Read(1, 255, std::span<uint8_t>{two}.first(1)).error != Error::InvalidArgument);
  CHECK(r.drv.SyncWrite(255, 2, id, two).ok());
}
