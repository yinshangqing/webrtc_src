/*
 *  Copyright (c) 2025 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "modules/audio_coding/codecs/opus/end_to_end_latency_manager.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "api/audio_codecs/opus/audio_decoder_opus_config.h"
#include "api/audio_codecs/opus/audio_encoder_opus_config.h"
#include "api/make_ref_counted.h"
#include "api/scoped_refptr.h"
#include "api/units/time_delta.h"
#include "modules/audio_coding/codecs/opus/e2e_latency_header.h"
#include "system_wrappers/include/clock.h"
#include "test/gmock.h"
#include "test/gtest.h"

namespace webrtc {

using ::testing::IsEmpty;
using ::testing::Not;

class EndToEndLatencyManagerTest : public ::testing::Test {
 protected:
  SimulatedClock clock_{10000};
  scoped_refptr<EndToEndLatencyManager> manager_ =
      make_ref_counted<EndToEndLatencyManager>(&clock_);
};

TEST_F(EndToEndLatencyManagerTest, UpdatesEncoderConfig) {
  AudioEncoderOpusConfig config;
  config.e2e_latency_enabled = true;

  manager_->UpdateEncoderConfig(config);

  EXPECT_TRUE(config.e2e_latency_enabled);
  EXPECT_TRUE(config.append_latency_metadata);
}

TEST_F(EndToEndLatencyManagerTest, UpdatesDecoderConfig) {
  AudioDecoderOpusConfig config;
  config.e2e_latency_enabled = true;

  manager_->UpdateDecoderConfig(config);

  EXPECT_TRUE(config.e2e_latency_enabled);
  EXPECT_TRUE(config.on_latency_metadata);
}

TEST_F(EndToEndLatencyManagerTest, AppendsPingWhenIntervalPassed) {
  AudioEncoderOpusConfig config;
  config.e2e_latency_enabled = true;
  manager_->UpdateEncoderConfig(config);
  ASSERT_TRUE(config.append_latency_metadata);

  std::vector<uint8_t> payload = {1, 2, 3};

  // Initial call - should append Ping.
  clock_.AdvanceTime(TimeDelta::Millis(1000));  // Advance to non-zero.
  config.append_latency_metadata(12345, payload);

  EXPECT_GT(payload.size(), 3u);
  auto header = E2ELatencyHeader::Parse(payload);
  ASSERT_TRUE(header.has_value());
  EXPECT_EQ(header->capture_timestamp_ms, clock_.TimeInMilliseconds());
  EXPECT_FALSE(header->receiver_delay_ms.has_value());  // Ping has no delay.

  // Immediate subsequent call - should NOT append Ping (interval not passed).
  size_t size_with_ping = payload.size();
  payload = {1, 2, 3};
  config.append_latency_metadata(12345, payload);
  EXPECT_EQ(payload.size(), 3u);

  // Advance time > interval.
  clock_.AdvanceTime(
      TimeDelta::Millis(EndToEndLatencyManager::kPingIntervalMs + 1));
  config.append_latency_metadata(12345, payload);
  EXPECT_EQ(payload.size(), size_with_ping);  // Should append again.
}

TEST_F(EndToEndLatencyManagerTest, RespondsWithPong) {
  AudioEncoderOpusConfig enc_config;
  enc_config.e2e_latency_enabled = true;
  manager_->UpdateEncoderConfig(enc_config);
  AudioDecoderOpusConfig dec_config;
  dec_config.e2e_latency_enabled = true;
  manager_->UpdateDecoderConfig(dec_config);

  // 1. Simulate receiving a Ping.
  int64_t ping_send_time = 1000;
  clock_.AdvanceTimeMilliseconds(
      ping_send_time + 50 -
      clock_.TimeInMilliseconds());  // Arrived 50ms later.

  std::vector<uint8_t> ping_payload = {0};
  E2ELatencyHeader ping_header;
  ping_header.capture_timestamp_ms = ping_send_time;
  ping_header.AppendTo(ping_payload);

  // Extract metadata (simulate decoder behavior).
  auto parsed_header = E2ELatencyHeader::Parse(ping_payload);
  ASSERT_TRUE(parsed_header.has_value());
  size_t header_size = ping_payload.size() - 1;
  dec_config.on_latency_metadata(
      std::span<const uint8_t>(ping_payload).subspan(1, header_size));

  // 2. Simulate encoding next frame - should contain Pong.
  clock_.AdvanceTime(TimeDelta::Millis(10));  // Processing delay.
  std::vector<uint8_t> enc_payload = {1, 2, 3};
  enc_config.append_latency_metadata(555, enc_payload);

  auto pong_header = E2ELatencyHeader::Parse(enc_payload);
  ASSERT_TRUE(pong_header.has_value());
  EXPECT_EQ(pong_header->capture_timestamp_ms, ping_send_time);
  EXPECT_TRUE(pong_header->receiver_delay_ms.has_value());
  EXPECT_EQ(*pong_header->receiver_delay_ms, 10);  // 10ms delay.
}

}  // namespace webrtc
