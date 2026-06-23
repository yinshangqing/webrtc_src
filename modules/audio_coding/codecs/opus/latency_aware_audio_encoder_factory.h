/*
 *  Copyright (c) 2025 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#ifndef MODULES_AUDIO_CODING_CODECS_OPUS_LATENCY_AWARE_AUDIO_ENCODER_FACTORY_H_
#define MODULES_AUDIO_CODING_CODECS_OPUS_LATENCY_AWARE_AUDIO_ENCODER_FACTORY_H_

#include <memory>
#include <optional>
#include <vector>

#include "api/audio_codecs/audio_encoder.h"
#include "api/audio_codecs/audio_encoder_factory.h"
#include "api/audio_codecs/audio_format.h"
#include "api/environment/environment.h"
#include "api/scoped_refptr.h"
#include "modules/audio_coding/codecs/opus/end_to_end_latency_manager.h"
#include "rtc_base/system/rtc_export.h"

namespace webrtc {

// A wrapper around an AudioEncoderFactory that injects EndToEndLatencyManager
// callbacks into created Opus encoders.
class RTC_EXPORT LatencyAwareAudioEncoderFactory : public AudioEncoderFactory {
 public:
  LatencyAwareAudioEncoderFactory(
      scoped_refptr<AudioEncoderFactory> factory,
      scoped_refptr<EndToEndLatencyManager> latency_manager);

  std::vector<AudioCodecSpec> GetSupportedEncoders() override;

  std::optional<AudioCodecInfo> QueryAudioEncoder(
      const SdpAudioFormat& format) override;

  std::unique_ptr<AudioEncoder> Create(const Environment& env,
                                       const SdpAudioFormat& format,
                                       Options options) override;

 private:
  const scoped_refptr<AudioEncoderFactory> factory_;
  const scoped_refptr<EndToEndLatencyManager> latency_manager_;
};

scoped_refptr<AudioEncoderFactory> CreateLatencyAwareOpusAudioEncoderFactory(
    scoped_refptr<EndToEndLatencyManager> manager,
    scoped_refptr<AudioEncoderFactory> factory);

}  // namespace webrtc

#endif  // MODULES_AUDIO_CODING_CODECS_OPUS_LATENCY_AWARE_AUDIO_ENCODER_FACTORY_H_
