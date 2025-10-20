/*
 *  Copyright (c) 2025 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#ifndef VIDEO_TIMING_SIMULATOR_RENDERING_SIMULATOR_H_
#define VIDEO_TIMING_SIMULATOR_RENDERING_SIMULATOR_H_

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "api/environment/environment.h"
#include "api/units/time_delta.h"
#include "api/units/timestamp.h"
#include "logging/rtc_event_log/rtc_event_log_parser.h"
#include "modules/video_coding/timing/timing.h"
#include "video/timing/simulator/assembled_frame.h"

namespace webrtc::video_timing_simulator {

// The `RenderingSimulator` takes an `ParsedRtcEventLog` and produces a
// sequence of metadata about decoded and rendered frames that were contained in
// the log.
class RenderingSimulator {
 public:
  struct Config {
    using VideoTimingFactory =
        std::function<std::unique_ptr<VCMTiming>(Environment)>;

    std::string name;
    std::string field_trials_string;
    VideoTimingFactory video_timing_factory = [](Environment env) {
      return std::make_unique<VCMTiming>(&env.clock(), env.field_trials());
    };

    // `VideoStreamBufferController` configuration.
    TimeDelta render_delay = TimeDelta::Millis(10);
  };

  // Metadata about a single rendered frame.
  struct Frame {
    AssembledFrame assembled;

    // Frame timestamps.
    Timestamp render_timestamp = Timestamp::MinusInfinity();
    Timestamp decoded_timestamp = Timestamp::MinusInfinity();
    Timestamp rendered_timestamp = Timestamp::MinusInfinity();

    // Jitter buffer state at the time of this frame.
    int frames_dropped = 0;
    TimeDelta jitter_buffer_minimum_delay = TimeDelta::MinusInfinity();
    TimeDelta jitter_buffer_target_delay = TimeDelta::MinusInfinity();
    TimeDelta jitter_buffer_delay = TimeDelta::MinusInfinity();

    bool operator<(const Frame& other) const {
      return assembled < other.assembled;
    }

    TimeDelta PreDecodeBufferTime() const {
      return decoded_timestamp - assembled.assembled_timestamp;
    }

    // Time spent in the render buffer: from decoded to rendered.
    TimeDelta PostDecodeBufferTime() const {
      return rendered_timestamp - decoded_timestamp;
    }

    TimeDelta PostDecodeMargin() const {
      // TODO: b/423646186 - Plumb `render_delay` properly.
      return render_timestamp - rendered_timestamp - TimeDelta::Millis(10);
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

  // Metadata for all streams in the log.
  struct Results {
    std::string name;
    std::vector<Stream> streams;
  };

  explicit RenderingSimulator(Config config);
  ~RenderingSimulator();

  RenderingSimulator(const RenderingSimulator&) = delete;
  RenderingSimulator& operator=(const RenderingSimulator&) = delete;

  Results Simulate(const ParsedRtcEventLog& parsed_log) const;

 private:
  const Config config_;
};

}  // namespace webrtc::video_timing_simulator

#endif  // VIDEO_TIMING_SIMULATOR_RENDERING_SIMULATOR_H_
