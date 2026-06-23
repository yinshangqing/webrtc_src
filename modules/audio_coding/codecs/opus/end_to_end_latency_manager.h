/*
 *  Copyright (c) 2025 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#ifndef MODULES_AUDIO_CODING_CODECS_OPUS_END_TO_END_LATENCY_MANAGER_H_
#define MODULES_AUDIO_CODING_CODECS_OPUS_END_TO_END_LATENCY_MANAGER_H_

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "absl/functional/any_invocable.h"
#include "api/audio_codecs/opus/audio_decoder_opus_config.h"
#include "api/audio_codecs/opus/audio_encoder_opus_config.h"
#include "api/ref_count.h"
#include "api/sequence_checker.h"
#include "rtc_base/synchronization/mutex.h"
#include "rtc_base/system/no_unique_address.h"
#include "rtc_base/thread_annotations.h"
#include "system_wrappers/include/clock.h"

namespace webrtc {

class EndToEndLatencyManager : public RefCountInterface {
 public:
  explicit EndToEndLatencyManager(Clock* clock);
  ~EndToEndLatencyManager();

  static constexpr int kPingIntervalMs = 1000;

  // Updates the encoder config to include the latency metadata callback.
  void UpdateEncoderConfig(AudioEncoderOpusConfig& config);

  // Updates the decoder config to include the latency metadata callback.
  void UpdateDecoderConfig(AudioDecoderOpusConfig& config);

  void OnGetMetadata(uint32_t rtp_timestamp, std::vector<uint8_t>& metadata);
  void OnDecoderMetadata(std::span<const uint8_t> payload);

  void SetPingInterval(int64_t ping_interval_ms);
  void SetRttObserver(absl::AnyInvocable<void(int64_t)> observer);

  std::optional<int64_t> GetLastRttMs() const {
    MutexLock lock(&mutex_);
    return last_rtt_ms_;
  }

 private:
  Clock* const clock_;

  RTC_NO_UNIQUE_ADDRESS SequenceChecker decoder_checker_;
  RTC_NO_UNIQUE_ADDRESS SequenceChecker encoder_checker_;

  mutable Mutex mutex_;
  // Protocol:
  // Receiver echoes Ping timestamp + Receiver Delay.
  // Sender records Ping sent time.
  // RTT = T4 - T1 - Delay.

  // State for PONG.
  // If Decoder receives Ping, it sets `pending_pong_` with timestamp and
  // arrival time.
  struct PendingPong {
    int64_t capture_timestamp_ms;
    int64_t arrival_timestamp_ms;
  };
  std::optional<PendingPong> pending_pong_ RTC_GUARDED_BY(mutex_);

  // Last time we sent a Ping.
  int64_t last_ping_sent_ms_ RTC_GUARDED_BY(mutex_) = 0;

  // Last RTT measurement.
  std::optional<int64_t> last_rtt_ms_ RTC_GUARDED_BY(mutex_);

  int64_t ping_interval_ms_ RTC_GUARDED_BY(mutex_) = kPingIntervalMs;
  absl::AnyInvocable<void(int64_t)> rtt_observer_ RTC_GUARDED_BY(mutex_);
};

}  // namespace webrtc

#endif  // MODULES_AUDIO_CODING_CODECS_OPUS_END_TO_END_LATENCY_MANAGER_H_
