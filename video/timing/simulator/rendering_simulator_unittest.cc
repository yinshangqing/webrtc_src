/*
 *  Copyright (c) 2025 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "video/timing/simulator/rendering_simulator.h"

#include <memory>

#include "absl/strings/string_view.h"
#include "logging/rtc_event_log/rtc_event_log_parser.h"
#include "test/gmock.h"
#include "test/gtest.h"
#include "video/timing/simulator/test/parse_rtc_event_log_from_resources.h"

namespace webrtc::video_timing_simulator {
namespace {

using ::testing::Eq;
using ::testing::SizeIs;

// TODO: b/423646186 - Add tests for logs with losses.

TEST(RenderingSimulatorTest, VideoRecvVp8) {
  std::unique_ptr<ParsedRtcEventLog> parsed_log =
      ParseRtcEventLogFromResources("video_recv_vp8_pt96");

  RenderingSimulator::Config config;
  RenderingSimulator simulator(config);
  RenderingSimulator::Results results = simulator.Simulate(*parsed_log);

  ASSERT_THAT(results.streams, SizeIs(1));
  const auto& stream = results.streams.front();
  EXPECT_THAT(stream.ssrc, Eq(3965119250));
  EXPECT_THAT(stream.frames, SizeIs(650));

  // Spot check the last frame.
  const auto& last_frame = stream.frames.back();
  EXPECT_THAT(last_frame.assembled.size, Eq(DataSize::Bytes(5582)));
  EXPECT_THAT(last_frame.assembled.payload_type, Eq(96));
  EXPECT_THAT(last_frame.assembled.rtp_timestamp, Eq(2498236561));
  EXPECT_THAT(last_frame.assembled.ssrc, stream.ssrc);
  EXPECT_THAT(last_frame.assembled.frame_id, Eq(649));
  EXPECT_THAT(last_frame.assembled.first_packet_arrival_timestamp,
              Eq(Timestamp::Millis(100964184)));
  EXPECT_THAT(last_frame.assembled.last_packet_arrival_timestamp,
              Eq(Timestamp::Millis(100964194)));
  EXPECT_THAT(last_frame.assembled.assembled_timestamp,
              Eq(last_frame.assembled.last_packet_arrival_timestamp));
  EXPECT_THAT(last_frame.assembled.assembled_timestamp,
              Eq(last_frame.assembled.last_packet_arrival_timestamp));
  // EXPECT_THAT(last_frame.render_timestamp,
  //             Eq(Timestamp::Millis(100942625)));
  // EXPECT_THAT(last_frame.decoded_timestamp,
  //             Eq(Timestamp::Millis(100942625)));
  // EXPECT_THAT(last_frame.rendered_timestamp,
  //             Eq(Timestamp::Millis(100942625)));

  // EXPECT_THAT(last_frame.frames_dropped, Eq(0));
  // EXPECT_THAT(last_frame.jitter_buffer_minimum_delay,
  //             Eq(TimeDelta::Micros(11161)));
  // EXPECT_THAT(last_frame.jitter_buffer_target_delay,
  //             Eq(TimeDelta::Micros(11161)));
  // EXPECT_THAT(last_frame.jitter_buffer_delay, Eq(TimeDelta::Millis(62)));
}

TEST(RenderingSimulatorTest, VideoRecvVp9) {
  std::unique_ptr<ParsedRtcEventLog> parsed_log =
      ParseRtcEventLogFromResources("video_recv_vp9_pt98");

  RenderingSimulator::Config config;
  RenderingSimulator simulator(config);
  RenderingSimulator::Results results = simulator.Simulate(*parsed_log);

  ASSERT_THAT(results.streams, SizeIs(1));
  const auto& stream = results.streams.front();
  EXPECT_THAT(stream.ssrc, Eq(2849747025));
  EXPECT_THAT(stream.frames, SizeIs(1493));

  // Spot check the last frame.
  const auto& last_frame = stream.frames.back();
  EXPECT_THAT(last_frame.assembled.size, Eq(DataSize::Bytes(6265)));
  EXPECT_THAT(last_frame.assembled.payload_type, Eq(98));
  EXPECT_THAT(last_frame.assembled.rtp_timestamp, Eq(2236817278));
  EXPECT_THAT(last_frame.assembled.ssrc, stream.ssrc);
  EXPECT_THAT(last_frame.assembled.frame_id, Eq(1493));
  EXPECT_THAT(last_frame.assembled.first_packet_arrival_timestamp,
              Eq(Timestamp::Millis(98768274)));
  EXPECT_THAT(last_frame.assembled.last_packet_arrival_timestamp,
              Eq(Timestamp::Millis(98768284)));
  EXPECT_THAT(last_frame.assembled.assembled_timestamp,
              Eq(last_frame.assembled.last_packet_arrival_timestamp));
  EXPECT_THAT(last_frame.assembled.assembled_timestamp,
              Eq(last_frame.assembled.last_packet_arrival_timestamp));
  EXPECT_THAT(last_frame.render_timestamp, Eq(Timestamp::Millis(98768325)));
  EXPECT_THAT(last_frame.decoded_timestamp, Eq(Timestamp::Micros(98768315261)));
  EXPECT_THAT(last_frame.rendered_timestamp,
              Eq(Timestamp::Micros(98768315261)));

  EXPECT_THAT(last_frame.frames_dropped, Eq(0));
  EXPECT_THAT(last_frame.jitter_buffer_minimum_delay,
              Eq(TimeDelta::Micros(26611)));
  EXPECT_THAT(last_frame.jitter_buffer_target_delay,
              Eq(TimeDelta::Micros(26611)));
  EXPECT_THAT(last_frame.jitter_buffer_delay, Eq(TimeDelta::Micros(41261)));
}

TEST(RenderingSimulatorTest, VideoRecvAv1) {
  std::unique_ptr<ParsedRtcEventLog> parsed_log =
      ParseRtcEventLogFromResources("video_recv_av1_pt45");

  RenderingSimulator::Config config;
  RenderingSimulator simulator(config);
  RenderingSimulator::Results results = simulator.Simulate(*parsed_log);

  ASSERT_THAT(results.streams, SizeIs(1));
  const auto& stream = results.streams.front();
  EXPECT_THAT(stream.ssrc, Eq(2805827407));
  EXPECT_THAT(stream.frames, SizeIs(1412));

  // Spot check the last frame.
  const auto& last_frame = stream.frames.back();
  EXPECT_THAT(last_frame.assembled.size, Eq(DataSize::Bytes(17559)));
  EXPECT_THAT(last_frame.assembled.payload_type, Eq(45));
  EXPECT_THAT(last_frame.assembled.rtp_timestamp, Eq(2213216087));
  EXPECT_THAT(last_frame.assembled.ssrc, stream.ssrc);
  EXPECT_THAT(last_frame.assembled.frame_id, Eq(1411));
  EXPECT_THAT(last_frame.assembled.first_packet_arrival_timestamp,
              Eq(Timestamp::Millis(98868810)));
  EXPECT_THAT(last_frame.assembled.last_packet_arrival_timestamp,
              Eq(Timestamp::Millis(98868830)));
  EXPECT_THAT(last_frame.assembled.assembled_timestamp,
              Eq(last_frame.assembled.last_packet_arrival_timestamp));
  EXPECT_THAT(last_frame.assembled.assembled_timestamp,
              Eq(last_frame.assembled.last_packet_arrival_timestamp));
  // EXPECT_THAT(last_frame.render_timestamp, Eq(Timestamp::Millis(98768325)));
  // EXPECT_THAT(last_frame.decoded_timestamp,
  // Eq(Timestamp::Micros(98768315261)));
  // EXPECT_THAT(last_frame.rendered_timestamp,
  //             Eq(Timestamp::Micros(98768315261)));

  // EXPECT_THAT(last_frame.frames_dropped, Eq(0));
  // EXPECT_THAT(last_frame.jitter_buffer_minimum_delay,
  //             Eq(TimeDelta::Micros(26611)));
  // EXPECT_THAT(last_frame.jitter_buffer_target_delay,
  //             Eq(TimeDelta::Micros(26611)));
  // EXPECT_THAT(last_frame.jitter_buffer_delay, Eq(TimeDelta::Micros(41261)));
}

TEST(RenderingSimulatorTest, VideoRecvSequentialJoinVp8Vp9Av1) {
  std::unique_ptr<ParsedRtcEventLog> parsed_log =
      ParseRtcEventLogFromResources("video_recv_sequential_join_vp8_vp9_av1");

  RenderingSimulator::Config config;
  RenderingSimulator simulator(config);
  RenderingSimulator::Results results = simulator.Simulate(*parsed_log);

  const auto& streams = results.streams;
  ASSERT_THAT(streams, SizeIs(3));

  EXPECT_THAT(streams[0].ssrc, Eq(2827012235));
  EXPECT_THAT(streams[0].frames, SizeIs(1746));
  EXPECT_THAT(streams[1].ssrc, Eq(1651489786));
  EXPECT_THAT(streams[1].frames, SizeIs(1157));
  EXPECT_THAT(streams[2].ssrc, Eq(1934275846));
  EXPECT_THAT(streams[2].frames, SizeIs(361));
}

}  // namespace
}  // namespace webrtc::video_timing_simulator
