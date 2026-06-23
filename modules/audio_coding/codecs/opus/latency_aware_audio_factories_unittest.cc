/*
 *  Copyright (c) 2025 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include <optional>

#include "api/audio_codecs/audio_decoder_factory.h"
#include "api/audio_codecs/audio_encoder_factory.h"
#include "api/audio_codecs/audio_format.h"
#include "api/environment/environment.h"
#include "api/environment/environment_factory.h"
#include "api/make_ref_counted.h"
#include "api/scoped_refptr.h"
#include "modules/audio_coding/codecs/opus/end_to_end_latency_manager.h"
#include "modules/audio_coding/codecs/opus/latency_aware_audio_decoder_factory.h"
#include "modules/audio_coding/codecs/opus/latency_aware_audio_encoder_factory.h"
#include "system_wrappers/include/clock.h"
#include "test/gmock.h"
#include "test/gtest.h"
#include "test/mock_audio_decoder_factory.h"
#include "test/mock_audio_encoder_factory.h"

namespace webrtc {
namespace {

using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

class LatencyAwareAudioFactoriesTest : public ::testing::Test {
 protected:
  LatencyAwareAudioFactoriesTest()
      : manager_(make_ref_counted<EndToEndLatencyManager>(&clock_)) {}

  SimulatedClock clock_{123456789};
  scoped_refptr<EndToEndLatencyManager> manager_;
};

TEST_F(LatencyAwareAudioFactoriesTest, EncoderFactoryCreatesOpusDirectly) {
  auto mock_factory = make_ref_counted<MockAudioEncoderFactory>();
  scoped_refptr<AudioEncoderFactory> factory_ptr = mock_factory;
  auto latency_factory =
      CreateLatencyAwareOpusAudioEncoderFactory(manager_, factory_ptr);

  // Expect inner factory to NOT be called for Opus.
  EXPECT_CALL(*mock_factory, Create).Times(0);

  // Create Opus (latency manager active).
  Environment env = CreateEnvironment();
  SdpAudioFormat format("opus", 48000, 2);
  AudioEncoderFactory::Options options;
  options.payload_type = 111;
  auto encoder = latency_factory->Create(env, format, options);
  EXPECT_NE(encoder, nullptr);
}

TEST_F(LatencyAwareAudioFactoriesTest, EncoderFactoryPassesThroughOtherCodecs) {
  auto mock_factory = make_ref_counted<MockAudioEncoderFactory>();
  scoped_refptr<AudioEncoderFactory> factory_ptr = mock_factory;
  auto latency_factory =
      CreateLatencyAwareOpusAudioEncoderFactory(manager_, factory_ptr);

  SdpAudioFormat format("isac", 16000, 1);

  // Expect inner factory TO be called for ISAC.
  EXPECT_CALL(*mock_factory, Create).WillOnce(Return(nullptr));

  Environment env = CreateEnvironment();
  AudioEncoderFactory::Options options;
  options.payload_type = 103;
  latency_factory->Create(env, format, options);
}

TEST_F(LatencyAwareAudioFactoriesTest, DecoderFactoryCreatesOpusDirectly) {
  auto mock_factory = make_ref_counted<MockAudioDecoderFactory>();
  scoped_refptr<AudioDecoderFactory> factory_ptr = mock_factory;
  auto latency_factory =
      CreateLatencyAwareOpusAudioDecoderFactory(manager_, factory_ptr);

  // Expect inner factory to NOT be called for Opus.
  EXPECT_CALL(*mock_factory, Create).Times(0);

  Environment env = CreateEnvironment();
  SdpAudioFormat format("opus", 48000, 2);
  auto decoder = latency_factory->Create(env, format, std::nullopt);
  EXPECT_NE(decoder, nullptr);
}

TEST_F(LatencyAwareAudioFactoriesTest, DecoderFactoryPassesThroughOtherCodecs) {
  auto mock_factory = make_ref_counted<MockAudioDecoderFactory>();
  scoped_refptr<AudioDecoderFactory> factory_ptr = mock_factory;
  auto latency_factory =
      CreateLatencyAwareOpusAudioDecoderFactory(manager_, factory_ptr);

  SdpAudioFormat format("isac", 16000, 1);

  // Expect inner factory TO be called.
  EXPECT_CALL(*mock_factory, Create).WillOnce(Return(nullptr));

  Environment env = CreateEnvironment();
  latency_factory->Create(env, format, std::nullopt);
}

}  // namespace
}  // namespace webrtc
