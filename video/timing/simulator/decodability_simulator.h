/*
 *  Copyright (c) 2025 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#ifndef VIDEO_TIMING_SIMULATOR_DECODABILITY_SIMULATOR_H_
#define VIDEO_TIMING_SIMULATOR_DECODABILITY_SIMULATOR_H_

#include <cstdint>
#include <vector>

#include "api/units/time_delta.h"
#include "api/units/timestamp.h"
#include "logging/rtc_event_log/rtc_event_log_parser.h"
#include "video/timing/simulator/assembled_frame.h"

namespace webrtc::video_timing_simulator {

// The `DecodabilitySimulator` takes an `ParsedRtcEventLog` and produces a
// sequence of metadata about decodable frames that were contained in the log.
class DecodabilitySimulator {
 public:
  // Metadata about a single decodable frame.
  struct Frame {
    AssembledFrame assembled;

    // Frame timestamps.
    Timestamp decodable_timestamp = Timestamp::MinusInfinity();

    bool operator<(const Frame& other) const {
      return assembled < other.assembled;
    }

    TimeDelta InterDecodableTime(const Frame& prev) const {
      return decodable_timestamp - prev.decodable_timestamp;
    }
  };

  struct Stream {
    uint32_t ssrc = 0;
    std::vector<Frame> frames;
    Timestamp stream_created_timestamp = Timestamp::MinusInfinity();

    bool IsEmpty() const { return frames.empty(); }

    bool operator<(const Stream& other) const {
      return (stream_created_timestamp < other.stream_created_timestamp) &&
             (ssrc < other.ssrc);
    }
  };

  struct Results {
    std::vector<Stream> streams;
  };

  DecodabilitySimulator() = default;
  ~DecodabilitySimulator() = default;

  DecodabilitySimulator(const DecodabilitySimulator&) = delete;
  DecodabilitySimulator& operator=(const DecodabilitySimulator&) = delete;

  Results Simulate(const ParsedRtcEventLog& parsed_log) const;
};

}  // namespace webrtc::video_timing_simulator

#endif  // VIDEO_TIMING_SIMULATOR_DECODABILITY_SIMULATOR_H_
