/*
 *  Copyright (c) 2025 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "modules/audio_coding/codecs/opus/latency_aware_audio_decoder_factory.h"

#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "absl/strings/match.h"
#include "api/audio_codecs/audio_codec_pair_id.h"
#include "api/audio_codecs/audio_decoder.h"
#include "api/audio_codecs/audio_decoder_factory.h"
#include "api/audio_codecs/audio_format.h"
#include "api/audio_codecs/opus/audio_decoder_opus.h"
#include "api/audio_codecs/opus/audio_decoder_opus_config.h"
#include "api/environment/environment.h"
#include "api/make_ref_counted.h"
#include "api/scoped_refptr.h"
#include "modules/audio_coding/codecs/opus/end_to_end_latency_manager.h"

namespace webrtc {

LatencyAwareAudioDecoderFactory::LatencyAwareAudioDecoderFactory(
    scoped_refptr<AudioDecoderFactory> factory,
    scoped_refptr<EndToEndLatencyManager> latency_manager)
    : factory_(std::move(factory)),
      latency_manager_(std::move(latency_manager)) {}

std::vector<AudioCodecSpec>
LatencyAwareAudioDecoderFactory::GetSupportedDecoders() {
  return factory_->GetSupportedDecoders();
}

bool LatencyAwareAudioDecoderFactory::IsSupportedDecoder(
    const SdpAudioFormat& format) {
  return factory_->IsSupportedDecoder(format);
}

std::unique_ptr<AudioDecoder> LatencyAwareAudioDecoderFactory::Create(
    const Environment& env,
    const SdpAudioFormat& format,
    std::optional<AudioCodecPairId> codec_pair_id) {
  if (absl::EqualsIgnoreCase(format.name, "opus") && latency_manager_) {
    std::optional<AudioDecoderOpusConfig> config =
        AudioDecoderOpus::SdpToConfig(format);
    if (config) {
      latency_manager_->UpdateDecoderConfig(*config);
      return AudioDecoderOpus::MakeAudioDecoder(env, std::move(*config));
    }
  }
  return factory_->Create(env, format, codec_pair_id);
}

scoped_refptr<AudioDecoderFactory> CreateLatencyAwareOpusAudioDecoderFactory(
    scoped_refptr<EndToEndLatencyManager> manager,
    scoped_refptr<AudioDecoderFactory> factory) {
  return make_ref_counted<LatencyAwareAudioDecoderFactory>(std::move(factory),
                                                           std::move(manager));
}

}  // namespace webrtc
