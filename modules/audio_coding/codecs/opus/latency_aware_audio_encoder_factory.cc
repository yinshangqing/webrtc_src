/*
 *  Copyright (c) 2025 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "modules/audio_coding/codecs/opus/latency_aware_audio_encoder_factory.h"

#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "absl/strings/match.h"
#include "api/audio_codecs/audio_encoder.h"
#include "api/audio_codecs/audio_encoder_factory.h"
#include "api/audio_codecs/audio_format.h"
#include "api/audio_codecs/opus/audio_encoder_opus.h"
#include "api/audio_codecs/opus/audio_encoder_opus_config.h"
#include "api/environment/environment.h"
#include "api/make_ref_counted.h"
#include "api/scoped_refptr.h"
#include "modules/audio_coding/codecs/opus/end_to_end_latency_manager.h"

namespace webrtc {

LatencyAwareAudioEncoderFactory::LatencyAwareAudioEncoderFactory(
    scoped_refptr<AudioEncoderFactory> factory,
    scoped_refptr<EndToEndLatencyManager> latency_manager)
    : factory_(std::move(factory)),
      latency_manager_(std::move(latency_manager)) {}

std::vector<AudioCodecSpec>
LatencyAwareAudioEncoderFactory::GetSupportedEncoders() {
  return factory_->GetSupportedEncoders();
}

std::optional<AudioCodecInfo>
LatencyAwareAudioEncoderFactory::QueryAudioEncoder(
    const SdpAudioFormat& format) {
  return factory_->QueryAudioEncoder(format);
}

std::unique_ptr<AudioEncoder> LatencyAwareAudioEncoderFactory::Create(
    const Environment& env,
    const SdpAudioFormat& format,
    Options options) {
  if (absl::EqualsIgnoreCase(format.name, "opus") && latency_manager_) {
    std::optional<AudioEncoderOpusConfig> config =
        AudioEncoderOpus::SdpToConfig(format);
    if (config) {
      latency_manager_->UpdateEncoderConfig(*config);
      return AudioEncoderOpus::MakeAudioEncoder(env, std::move(*config),
                                                options);
    }
  }
  return factory_->Create(env, format, options);
}

scoped_refptr<AudioEncoderFactory> CreateLatencyAwareOpusAudioEncoderFactory(
    scoped_refptr<EndToEndLatencyManager> manager,
    scoped_refptr<AudioEncoderFactory> factory) {
  return make_ref_counted<LatencyAwareAudioEncoderFactory>(std::move(factory),
                                                           std::move(manager));
}

}  // namespace webrtc
