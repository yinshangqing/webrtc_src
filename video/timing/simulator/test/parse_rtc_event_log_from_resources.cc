/*
 *  Copyright (c) 2025 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "video/timing/simulator/test/parse_rtc_event_log_from_resources.h"

#include <memory>
#include <string>

#include "absl/strings/string_view.h"
#include "logging/rtc_event_log/rtc_event_log_parser.h"
#include "rtc_base/checks.h"
#include "test/testsupport/file_utils.h"

namespace webrtc::video_timing_simulator {

namespace {

constexpr absl::string_view kResourcePathBase = "video/timing/simulator/";
constexpr absl::string_view kRtcEventLogExtension = "rtceventlog";

}  // namespace

std::unique_ptr<ParsedRtcEventLog> ParseRtcEventLogFromResources(
    absl::string_view resource_file_name) {
  auto parsed_log = std::make_unique<ParsedRtcEventLog>();
  std::string file_path =
      std::string(kResourcePathBase) + std::string(resource_file_name);
  ParsedRtcEventLog::ParseStatus status = parsed_log->ParseFile(
      test::ResourcePath(file_path, kRtcEventLogExtension));
  RTC_CHECK(status.ok());
  return parsed_log;
}

}  // namespace webrtc::video_timing_simulator
