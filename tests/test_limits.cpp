// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file test_limits.cpp
 * @brief Register values, both sides of the addressing and size limits, what a failed flush or
 * send leaves behind, and a combined reply that stops early.
 */
#include <array>
#include <cstdint>
#include <span>

#include "rig.hpp"

using dynamixel::DeviceReply;
using dynamixel::Error;
using dynamixel::Family;
using dynamixel::PingInfo;
using rig::V1Rig;
using rig::V2Rig;

namespace {

// Status Return Level as the servo stores it: 2 answers every instruction (factory default).
static_assert(static_cast<uint32_t>(dynamixel::StatusReturn::All) == 2U);
// The last indirect address entry of the upper block (e-Manual: X series, entry 56 at 632).
static_assert(dynamixel::Indirect(Family::X430, 56U).address_register == 632U);

// The error numbers a protocol 2.0 servo sends (e-Manual, Status Packet).
template <typename E>
constexpr uint32_t Code(E e) {
  return static_cast<uint32_t>(e);
}
static_assert(Code(dynamixel::Protocol2Error::ResultFail) == 1U);
static_assert(Code(dynamixel::Protocol2Error::InstructionError) == 2U);
static_assert(Code(dynamixel::Protocol2Error::CrcError) == 3U);
static_assert(Code(dynamixel::Protocol2Error::DataRangeError) == 4U);
static_assert(Code(dynamixel::Protocol2Error::DataLengthError) == 5U);
static_assert(Code(dynamixel::Protocol2Error::DataLimitError) == 6U);
static_assert(Code(dynamixel::Protocol2Error::AccessError) == 7U);

// A reply that was never filled in names no servo and no register.
static_assert(dynamixel::DeviceReply{}.id == 0U && dynamixel::DeviceReply{}.error_byte == 0U);
static_assert(dynamixel::PingInfo{}.id == 0U);
static_assert(dynamixel::ReplyInfo{}.id == 0U);

constexpr bool Divides(uint32_t rate, uint32_t expected_value) {
  uint8_t value = 0U;
  return dynamixel::BaudValueFor(Family::AxRxDx, rate, value) && (value == expected_value);
}
constexpr bool Offers(uint32_t rate) {
  uint8_t value = 0U;
  return dynamixel::BaudValueFor(Family::AxRxDx, rate, value);
}
// The divider scheme ends at n = 254: 2 000 000 / 255 is offered, 2 000 000 / 256 is not.
static_assert(Divides(2'000'000U / 255U, 254U));
static_assert(!Offers(2'000'000U / 256U));

constexpr Error ValidateRetries(uint8_t retries) {
  dynamixel::Config c{};
  c.retries = retries;
  return dynamixel::Validate(c);
}
static_assert(ValidateRetries(5U) == Error::Ok);
static_assert(ValidateRetries(6U) == Error::InvalidArgument);

} // namespace

TEST_CASE("Limits: protocol 1.0 takes address 255 and 250 bytes, not one more") {
  V1Rig r;
  const std::array<uint8_t, 251> data{};
  const std::span<const uint8_t> all{data};
  CHECK(r.drv.Write(1, 30, all.first(250)).error != Error::InvalidArgument);
  CHECK_EQ(r.drv.Write(1, 30, all).error, Error::InvalidArgument);
  CHECK(r.drv.Write(1, 255, all.first(1)).error != Error::InvalidArgument);
  CHECK_EQ(r.drv.Write(1, 256, all.first(1)).error, Error::InvalidArgument);
}

TEST_CASE("Limits: a failed input flush stops a Sync Write and a broadcast Ping before they send") {
  V2Rig r;
  const std::array<uint8_t, 1> ids{1};
  const std::array<uint8_t, 4> data{};
  std::array<PingInfo, 3> found{};
  const auto writes = r.bus.writes;
  r.bus.fail_flush = true;
  CHECK_EQ(
      r.drv.SyncWrite(116, 4, std::span<const uint8_t>{ids}, std::span<const uint8_t>{data}).error,
      Error::Bus);
  CHECK_EQ(r.drv.BroadcastPing(std::span<PingInfo>{found}).error, Error::Bus);
  CHECK_EQ(r.bus.writes, writes);
}

TEST_CASE("Limits: a Sync Read that cannot be sent still names every servo in the replies") {
  V2Rig r;
  const std::array<uint8_t, 3> ids{1, 2, 3};
  std::array<uint8_t, 12> out{};
  std::array<DeviceReply, 3> replies{};
  for (DeviceReply& d : replies) {
    d.id = 200U;
    d.result = Error::Ok;
  }
  r.bus.fail_write = true;
  CHECK_EQ(r.drv
               .SyncRead(132, 4, std::span<const uint8_t>{ids}, std::span<uint8_t>{out},
                         std::span<DeviceReply>{replies})
               .error,
           Error::Bus);
  for (std::size_t k = 0; k < replies.size(); ++k) {
    CHECK_EQ(replies[k].id, ids[k]);
    CHECK(replies[k].result != Error::Ok);
  }
}

TEST_CASE("Limits: every servo after the cut of a Fast Sync Read is a Timeout") {
  const std::array<uint8_t, 3> ids{1, 2, 3};
  // Header and instruction are 8 bytes; each part is error, ID, 4 data bytes and a CRC (8 bytes).
  for (int cut = 9; cut < 32; ++cut) {
    V2Rig r;
    std::array<uint8_t, 12> out{};
    std::array<DeviceReply, 3> replies{};
    r.bus.knob.truncate_to = cut;
    CHECK(!r.drv
               .FastSyncRead(132, 4, std::span<const uint8_t>{ids}, std::span<uint8_t>{out},
                             std::span<DeviceReply>{replies})
               .ok());
    bool cut_seen = false;
    for (const DeviceReply& d : replies) {
      CHECK(!cut_seen || (d.result == Error::Timeout));
      cut_seen = cut_seen || (d.result != Error::Ok);
    }
  }
}

TEST_CASE("Limits: a servo that rejects a Sync Read reports its error byte; the others report 0") {
  V2Rig r;
  r.bus.Find(2)->force_error = 7U; // access error
  const std::array<uint8_t, 2> ids{1, 2};
  std::array<uint8_t, 8> out{};
  std::array<DeviceReply, 2> replies{};
  CHECK(!r.drv
             .SyncRead(132, 4, std::span<const uint8_t>{ids}, std::span<uint8_t>{out},
                       std::span<DeviceReply>{replies})
             .ok());
  CHECK_EQ(replies[0].result, Error::Ok);
  CHECK_EQ(replies[0].error_byte, 0U);
  CHECK(replies[1].result != Error::Ok);
  CHECK_EQ(replies[1].error_byte, 7U);
}
