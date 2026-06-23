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

#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "absl/functional/any_invocable.h"
#include "api/audio_codecs/opus/audio_decoder_opus_config.h"
#include "api/audio_codecs/opus/audio_encoder_opus_config.h"
#include "api/sequence_checker.h"
#include "modules/audio_coding/codecs/opus/e2e_latency_header.h"
#include "rtc_base/logging.h"
#include "rtc_base/synchronization/mutex.h"
#include "system_wrappers/include/clock.h"

namespace webrtc {

namespace {}  // namespace

EndToEndLatencyManager::EndToEndLatencyManager(Clock* clock) : clock_(clock) {}

EndToEndLatencyManager::~EndToEndLatencyManager() = default;

void EndToEndLatencyManager::UpdateEncoderConfig(
    AudioEncoderOpusConfig& config) {
  if (config.e2e_latency_enabled) {
    config.append_latency_metadata = [this](uint32_t rtp_timestamp,
                                            std::vector<uint8_t>& metadata) {
      OnGetMetadata(rtp_timestamp, metadata);
    };
  }
}

void EndToEndLatencyManager::UpdateDecoderConfig(
    AudioDecoderOpusConfig& config) {
  if (config.e2e_latency_enabled) {
    config.on_latency_metadata = [this](std::span<const uint8_t> payload) {
      OnDecoderMetadata(payload);
    };
  }
}

void EndToEndLatencyManager::SetPingInterval(int64_t ping_interval_ms) {
  MutexLock lock(&mutex_);
  ping_interval_ms_ = ping_interval_ms;
}

void EndToEndLatencyManager::SetRttObserver(
    absl::AnyInvocable<void(int64_t)> observer) {
  MutexLock lock(&mutex_);
  rtt_observer_ = std::move(observer);
}

void EndToEndLatencyManager::OnGetMetadata(uint32_t rtp_timestamp,
                                           std::vector<uint8_t>& metadata) {
  // Typically (always?) on the "AudioEncoder" TaskQueue.
  RTC_DCHECK_RUN_ON(&encoder_checker_);
  E2ELatencyHeader header;
  bool should_append = false;
  int64_t now_ms = clock_->TimeInMilliseconds();

  MutexLock lock(&mutex_);

  // High priority: Send Pong if available.
  if (pending_pong_) {
    header.capture_timestamp_ms = pending_pong_->capture_timestamp_ms;
    int64_t delay_ms = now_ms - pending_pong_->arrival_timestamp_ms;
    if (delay_ms < 0)
      delay_ms = 0;
    header.receiver_delay_ms = delay_ms;
    pending_pong_.reset();
    should_append = true;
  } else {
    // Send Ping if interval passed.
    if (now_ms - last_ping_sent_ms_ >= ping_interval_ms_) {
      header.capture_timestamp_ms = now_ms;
      last_ping_sent_ms_ = now_ms;
      should_append = true;
    }
  }

  if (should_append) {
    header.AppendTo(metadata);
  }
}

void EndToEndLatencyManager::OnDecoderMetadata(
    std::span<const uint8_t> payload) {
  RTC_DCHECK_RUN_ON(&decoder_checker_);
  auto header = E2ELatencyHeader::Parse(payload);
  if (!header)
    return;

  // TODO(tommi): Don't use a mutex.
  MutexLock lock(&mutex_);

  if (header->receiver_delay_ms) {
    // It's a Pong.
    if (header->capture_timestamp_ms) {
      // TODO(tommi): Should we somehow verify that this timestamp is something
      // we've sent before? Also, use Timestamp.
      // For the full mouth-to-ear latency number, we'd also need to know the
      // approximate delay from here to rendering.
      int64_t now_ms = clock_->TimeInMilliseconds();
      int64_t delta = now_ms - *header->capture_timestamp_ms;
      // `receiver_delay_ms` represents the time elapsed between receiving a
      // Ping (in the decoder) and sending the corresponding Pong (in the
      // encoder). It currently accounts for the processing time on the
      // receiving peer so it can be subtracted or otherwise accounted for from
      // the total Round Trip Time (RTT). If subtracted, then the resulting rtt
      // only represents the network rtt as far as the receiver goes
      // (subtracting fully-receiver side processing time).
      //
      // Getting closer to measuring the full mouth-to-ear latency:
      //
      // What could be improved as far as this goes is to map the arrival time
      // of the Ping request to a local 'now' timestamp, called "ping-now". When
      // eventually sending the remote(ping)-capture-timestamp back to the
      // sender, create a new 'pong-now' timestamp. Then compare ping-now
      // timestamp to the local capture timestamp (local-ts). If ping-now and
      // local-ts are equal, then the diff between ping-now and pong-now, is the
      // length of the local capture pipeline. If ping-now is greater than
      // local-ts, then that delta should be added to the local capture
      // pipeline. If ping-now is smaller than local-ts, then that delta should
      // be subtracted from the local capture pipeline. What remains is to have
      // a good strategy to understand the length of the local rendering
      // pipeline.
      int64_t rtt = delta - *header->receiver_delay_ms;
      RTC_LOG(LS_INFO) << "Got audio pong: now=" << now_ms
                       << "ms capture=" << *header->capture_timestamp_ms
                       << "ms (delta=" << delta
                       << "ms receiver_delay=" << *header->receiver_delay_ms
                       << "ms. total rtt=" << rtt << "ms";
      last_rtt_ms_ = rtt;
      if (rtt_observer_) {
        rtt_observer_(rtt);
      }
    }
  } else if (header->capture_timestamp_ms) {
    // It's a Ping (Request). Store for Pong.
    pending_pong_ = PendingPong{*header->capture_timestamp_ms,
                                clock_->TimeInMilliseconds()};
  }
}

}  // namespace webrtc
