/*
 *  Copyright (c) 2025 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#ifndef VIDEO_TIMING_SIMULATOR_ASSEMBLED_FRAME_H_
#define VIDEO_TIMING_SIMULATOR_ASSEMBLED_FRAME_H_

#include <cstdint>

#include "api/units/data_size.h"
#include "api/units/time_delta.h"
#include "api/units/timestamp.h"
#include "api/video/encoded_frame.h"
#include "rtc_base/checks.h"

namespace webrtc::video_timing_simulator {

// Metadata about a single assembled frame.
struct AssembledFrame {
  // Frame information.
  int num_packets = 0;
  DataSize size = DataSize::Zero();

  // RTP header information.
  int payload_type = 0;
  uint32_t rtp_timestamp = 0;
  uint32_t ssrc = 0;

  // Dependency descriptor information.
  int64_t frame_id = -1;
  int64_t spatial_id = -1;
  int64_t temporal_id = -1;
  int num_references = -1;

  // Packet timestamps.
  Timestamp first_packet_arrival_timestamp = Timestamp::PlusInfinity();
  Timestamp last_packet_arrival_timestamp = Timestamp::MinusInfinity();

  // Frame timestamps.
  Timestamp assembled_timestamp = Timestamp::MinusInfinity();

  bool operator<(const AssembledFrame& other) const {
    RTC_DCHECK_EQ(ssrc, other.ssrc)
        << "Do not try to order frames between streams";
    return frame_id < other.frame_id;
  }

  bool IsKeyframe() const { return num_references == 0; }

  DataSize InterFrameSize(const AssembledFrame& prev) const {
    return size - prev.size;
  }

  TimeDelta InterDepartureTime(const AssembledFrame& prev) const {
    // TODO: b/423646186 - Handle wrap-around.
    return TimeDelta::Millis(
        static_cast<int64_t>(rtp_timestamp - prev.rtp_timestamp) / 90);
  }

  TimeDelta InterAssemblyTime(const AssembledFrame& prev) const {
    return assembled_timestamp - prev.assembled_timestamp;
  }

  // Time spent in the packet buffer: from first to last packet.
  TimeDelta AssemblyDuration() const {
    return last_packet_arrival_timestamp - first_packet_arrival_timestamp;
  }
};

// Builder.
AssembledFrame BuildAssembledFrame(const EncodedFrame& assembled_frame,
                                   Timestamp now);

}  // namespace webrtc::video_timing_simulator

#endif  // VIDEO_TIMING_SIMULATOR_ASSEMBLED_FRAME_H_
