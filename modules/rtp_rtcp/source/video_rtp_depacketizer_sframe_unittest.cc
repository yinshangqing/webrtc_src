/*
 *  Copyright 2026 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "modules/rtp_rtcp/source/video_rtp_depacketizer_sframe.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "modules/rtp_rtcp/source/rtp_packet_received.h"
#include "modules/rtp_rtcp/source/sframe_descriptor.h"
#include "modules/rtp_rtcp/source/sframe_rtp_packet_received.h"
#include "test/gmock.h"
#include "test/gtest.h"

namespace webrtc {
namespace {

using ::testing::ElementsAreArray;

// Builds an RtpPacketReceived whose payload is `descriptor` followed by
// `inner_payload`. Header fields are set to recognizable values so we can
// verify they survive depacketization unchanged.
RtpPacketReceived MakeReceivedPacket(uint8_t descriptor,
                                     std::vector<uint8_t> inner_payload) {
  RtpPacketReceived packet;
  packet.SetSequenceNumber(0x4242);
  packet.SetTimestamp(0xDEADBEEF);
  packet.SetPayloadType(96);
  std::vector<uint8_t> payload;
  payload.reserve(1 + inner_payload.size());
  payload.push_back(descriptor);
  payload.insert(payload.end(), inner_payload.begin(), inner_payload.end());
  packet.SetPayload(payload);
  return packet;
}

TEST(VideoRtpDepacketizerSframeTest, ReturnsNullOnEmptyPayload) {
  RtpPacketReceived packet;
  packet.SetSequenceNumber(1);
  packet.SetTimestamp(2);
  packet.SetPayloadType(96);
  packet.SetPayload({});
  EXPECT_EQ(VideoRtpDepacketizerSframe::Parse(packet), nullptr);
}

TEST(VideoRtpDepacketizerSframeTest, ParsesAllFlagCombinationsForKFrame) {
  // T=0 (kFrame) crossed with all four S/E combinations.
  struct Case {
    uint8_t descriptor;
    bool expected_start;
    bool expected_end;
  };
  const Case cases[] = {
      {0x00, false, false},                    // middle
      {SFrameDescriptor::kSBit, true, false},  // start
      {SFrameDescriptor::kEBit, false, true},  // end
      {SFrameDescriptor::kSBit | SFrameDescriptor::kEBit, true, true},
  };
  for (const Case& c : cases) {
    SCOPED_TRACE(static_cast<int>(c.descriptor));
    RtpPacketReceived packet = MakeReceivedPacket(c.descriptor, {0x11, 0x22});
    auto parsed = VideoRtpDepacketizerSframe::Parse(packet);
    ASSERT_NE(parsed, nullptr);
    EXPECT_EQ(parsed->descriptor().start, c.expected_start);
    EXPECT_EQ(parsed->descriptor().end, c.expected_end);
    EXPECT_EQ(parsed->descriptor().encryption_level,
              SframeEncryptionLevel::kFrame);
  }
}

TEST(VideoRtpDepacketizerSframeTest, ParsesTBitAsPacketEncryptionLevel) {
  const uint8_t descriptor = SFrameDescriptor::kSBit | SFrameDescriptor::kEBit |
                             SFrameDescriptor::kTBit;
  RtpPacketReceived packet = MakeReceivedPacket(descriptor, {0xAA});
  auto parsed = VideoRtpDepacketizerSframe::Parse(packet);
  ASSERT_NE(parsed, nullptr);
  EXPECT_TRUE(parsed->descriptor().start);
  EXPECT_TRUE(parsed->descriptor().end);
  EXPECT_EQ(parsed->descriptor().encryption_level,
            SframeEncryptionLevel::kPacket);
}

TEST(VideoRtpDepacketizerSframeTest, StripsDescriptorByteFromPayload) {
  const std::vector<uint8_t> inner = {0x01, 0x02, 0x03, 0x04, 0x05};
  RtpPacketReceived packet = MakeReceivedPacket(
      SFrameDescriptor::kSBit | SFrameDescriptor::kEBit, inner);
  auto parsed = VideoRtpDepacketizerSframe::Parse(packet);
  ASSERT_NE(parsed, nullptr);
  EXPECT_THAT(parsed->packet().payload(), ElementsAreArray(inner));
}

TEST(VideoRtpDepacketizerSframeTest, AcceptsDescriptorOnlyPayload) {
  RtpPacketReceived packet =
      MakeReceivedPacket(SFrameDescriptor::kSBit | SFrameDescriptor::kEBit, {});
  auto parsed = VideoRtpDepacketizerSframe::Parse(packet);
  ASSERT_NE(parsed, nullptr);
  EXPECT_EQ(parsed->packet().payload().size(), 0u);
  EXPECT_TRUE(parsed->descriptor().start);
  EXPECT_TRUE(parsed->descriptor().end);
}

TEST(VideoRtpDepacketizerSframeTest, IgnoresReservedBits) {
  // Reserved low-5-bits (mask 0x1F) must be ignored on parse.
  RtpPacketReceived packet = MakeReceivedPacket(
      SFrameDescriptor::kSBit | SFrameDescriptor::kEBit | 0x1F, {0xFF});
  auto parsed = VideoRtpDepacketizerSframe::Parse(packet);
  ASSERT_NE(parsed, nullptr);
  EXPECT_TRUE(parsed->descriptor().start);
  EXPECT_TRUE(parsed->descriptor().end);
  EXPECT_EQ(parsed->descriptor().encryption_level,
            SframeEncryptionLevel::kFrame);
}

TEST(VideoRtpDepacketizerSframeTest, PreservesRtpHeaderFields) {
  RtpPacketReceived packet = MakeReceivedPacket(
      SFrameDescriptor::kSBit | SFrameDescriptor::kEBit, {0xAB, 0xCD});
  auto parsed = VideoRtpDepacketizerSframe::Parse(packet);
  ASSERT_NE(parsed, nullptr);
  EXPECT_EQ(parsed->SequenceNumber(), 0x4242);
  EXPECT_EQ(parsed->Timestamp(), 0xDEADBEEFu);
  EXPECT_EQ(parsed->PayloadType(), 96);
}

TEST(VideoRtpDepacketizerSframeTest, ParsesAllEightSETCombinations) {
  // Exhaustively walk the 2^3 = 8 (S, E, T) descriptor combinations.
  for (uint8_t bits = 0; bits < 8; ++bits) {
    const bool expect_s = (bits & 0b100) != 0;
    const bool expect_e = (bits & 0b010) != 0;
    const bool expect_t = (bits & 0b001) != 0;
    const uint8_t descriptor = (expect_s ? SFrameDescriptor::kSBit : 0) |
                               (expect_e ? SFrameDescriptor::kEBit : 0) |
                               (expect_t ? SFrameDescriptor::kTBit : 0);
    SCOPED_TRACE(static_cast<int>(descriptor));
    RtpPacketReceived packet = MakeReceivedPacket(descriptor, {0x55});
    auto parsed = VideoRtpDepacketizerSframe::Parse(packet);
    ASSERT_NE(parsed, nullptr);
    EXPECT_EQ(parsed->descriptor().start, expect_s);
    EXPECT_EQ(parsed->descriptor().end, expect_e);
    EXPECT_EQ(parsed->descriptor().encryption_level,
              expect_t ? SframeEncryptionLevel::kPacket
                       : SframeEncryptionLevel::kFrame);
  }
}

TEST(VideoRtpDepacketizerSframeTest, PreservesLargePayloadBytes) {
  // Build a 1000-byte payload with a recognizable pattern; verify the
  // stripped payload matches the inner bytes exactly.
  std::vector<uint8_t> inner_payload(1000);
  for (size_t i = 0; i < inner_payload.size(); ++i) {
    inner_payload[i] = static_cast<uint8_t>((i * 17) & 0xFF);
  }
  RtpPacketReceived packet = MakeReceivedPacket(
      SFrameDescriptor::kSBit | SFrameDescriptor::kEBit, inner_payload);
  auto parsed = VideoRtpDepacketizerSframe::Parse(packet);
  ASSERT_NE(parsed, nullptr);
  EXPECT_THAT(parsed->packet().payload(), ElementsAreArray(inner_payload));
}

TEST(VideoRtpDepacketizerSframeTest, PreservesMarkerBit) {
  for (bool marker : {false, true}) {
    SCOPED_TRACE(marker);
    RtpPacketReceived packet = MakeReceivedPacket(
        SFrameDescriptor::kSBit | SFrameDescriptor::kEBit, {0xAA});
    packet.SetMarker(marker);
    auto parsed = VideoRtpDepacketizerSframe::Parse(packet);
    ASSERT_NE(parsed, nullptr);
    EXPECT_EQ(parsed->packet().Marker(), marker);
  }
}

TEST(VideoRtpDepacketizerSframeTest, PreservesSsrc) {
  RtpPacketReceived packet = MakeReceivedPacket(
      SFrameDescriptor::kSBit | SFrameDescriptor::kEBit, {0xAA});
  packet.SetSsrc(0xCAFEBABE);
  auto parsed = VideoRtpDepacketizerSframe::Parse(packet);
  ASSERT_NE(parsed, nullptr);
  EXPECT_EQ(parsed->packet().Ssrc(), 0xCAFEBABEu);
}

TEST(VideoRtpDepacketizerSframeTest, ReturnedPacketIsIndependentCopy) {
  // Mutating the source packet after Parse() must not affect the parsed
  // result; Parse() returns an owned copy of the RtpPacketReceived.
  RtpPacketReceived packet = MakeReceivedPacket(
      SFrameDescriptor::kSBit | SFrameDescriptor::kEBit, {0x11, 0x22});
  auto parsed = VideoRtpDepacketizerSframe::Parse(packet);
  ASSERT_NE(parsed, nullptr);
  const uint16_t original_seq = parsed->packet().SequenceNumber();
  const uint32_t original_ts = parsed->packet().Timestamp();
  packet.SetSequenceNumber(0xFFFF);
  packet.SetTimestamp(0xFFFFFFFF);
  packet.SetPayload(std::vector<uint8_t>{0x00});
  EXPECT_EQ(parsed->packet().SequenceNumber(), original_seq);
  EXPECT_EQ(parsed->packet().Timestamp(), original_ts);
  EXPECT_THAT(parsed->packet().payload(), ElementsAreArray({0x11, 0x22}));
}

}  // namespace
}  // namespace webrtc
