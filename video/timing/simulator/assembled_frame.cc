/*
 *  Copyright (c) 2025 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "video/timing/simulator/assembled_frame.h"

#include <algorithm>
#include <cstdint>

#include "api/rtp_packet_infos.h"
#include "api/units/data_size.h"
#include "api/units/timestamp.h"
#include "api/video/encoded_frame.h"
#include "rtc_base/checks.h"

namespace webrtc::video_timing_simulator {

namespace {

struct FrameArrivalTimestamps {
  Timestamp first_packet = Timestamp::PlusInfinity();
  Timestamp last_packet = Timestamp::MinusInfinity();
};

// Find first and last arrival timestamps in the `RtpPacketInfos`.
FrameArrivalTimestamps GetFrameArrivalTimestamps(
    const RtpPacketInfos& rtp_packet_infos) {
  FrameArrivalTimestamps frame_arrival;
  for (const auto& rtp_packet_info : rtp_packet_infos) {
    const Timestamp& receive_time = rtp_packet_info.receive_time();
    if (receive_time.IsFinite()) {
      frame_arrival.first_packet =
          std::min(frame_arrival.first_packet, receive_time);
      frame_arrival.last_packet =
          std::max(frame_arrival.last_packet, receive_time);
    }
  }
  return frame_arrival;
}

}  // namespace

AssembledFrame BuildAssembledFrame(const EncodedFrame& assembled_frame,
                                   Timestamp now) {
  RTC_DCHECK(!assembled_frame.PacketInfos().empty());
  uint32_t ssrc = assembled_frame.PacketInfos()[0].ssrc();
  for (const auto& rtp_packet_info : assembled_frame.PacketInfos()) {
    RTC_DCHECK_EQ(rtp_packet_info.ssrc(), ssrc);
  }

  FrameArrivalTimestamps frame_arrival_timestamps =
      GetFrameArrivalTimestamps(assembled_frame.PacketInfos());

  return AssembledFrame{
      .num_packets = static_cast<int>(assembled_frame.PacketInfos().size()),
      .size = DataSize::Bytes(assembled_frame.size()),
      .payload_type = static_cast<int>(assembled_frame.PayloadType()),
      .rtp_timestamp = assembled_frame.RtpTimestamp(),
      .ssrc = ssrc,
      .frame_id = assembled_frame.Id(),
      .spatial_id = assembled_frame.SpatialIndex().value_or(0),
      .temporal_id = assembled_frame.TemporalIndex().value_or(0),
      .num_references = static_cast<int>(assembled_frame.num_references),
      .first_packet_arrival_timestamp = frame_arrival_timestamps.first_packet,
      .last_packet_arrival_timestamp = frame_arrival_timestamps.last_packet,
      .assembled_timestamp = now};
}

}  // namespace webrtc::video_timing_simulator
