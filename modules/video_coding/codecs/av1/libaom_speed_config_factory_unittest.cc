// Copyright (c) 2025 The WebRTC project authors. All Rights Reserved.
//
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file in the root of the source
// tree. An additional intellectual property rights grant can be found
// in the file PATENTS.  All contributing project authors may
// be found in the AUTHORS file in the root of the source tree.

#include "modules/video_coding/codecs/av1/libaom_speed_config_factory.h"

#include <algorithm>

#include "api/field_trials.h"
#include "api/field_trials_view.h"
#include "api/video_codecs/encoder_speed_controller.h"
#include "api/video_codecs/video_codec.h"
#include "test/gmock.h"
#include "test/gtest.h"

namespace webrtc {
namespace {

using ::testing::SizeIs;

struct TestParams {
  VideoCodecComplexity complexity;
  int expected_num_levels;
};

class LibaomSpeedConfigFactoryTest
    : public ::testing::TestWithParam<TestParams> {
 public:
  LibaomSpeedConfigFactoryTest() : field_trials_("") {}

 protected:
  FieldTrials field_trials_;
};

INSTANTIATE_TEST_SUITE_P(
    All,
    LibaomSpeedConfigFactoryTest,
    ::testing::Values(TestParams{VideoCodecComplexity::kComplexityLow, 2},
                      TestParams{VideoCodecComplexity::kComplexityNormal, 3},
                      TestParams{VideoCodecComplexity::kComplexityHigh, 8},
                      TestParams{VideoCodecComplexity::kComplexityHigher,
                                 10},  // > 720p
                      TestParams{VideoCodecComplexity::kComplexityMax, 15}));

TEST_P(LibaomSpeedConfigFactoryTest, GetSpeedConfigLevels) {
  const TestParams& params = GetParam();
  LibaomSpeedConfigFactory factory(params.complexity,
                                   VideoCodecMode::kRealtimeVideo);
  EncoderSpeedController::Config config =
      factory.GetSpeedConfig(1280, 720, 3, field_trials_);
  EXPECT_THAT(config.speed_levels, SizeIs(params.expected_num_levels));
}

TEST_F(LibaomSpeedConfigFactoryTest, GetSpeedConfigHigherComplexityLowRes) {
  LibaomSpeedConfigFactory factory(VideoCodecComplexity::kComplexityHigher,
                                   VideoCodecMode::kRealtimeVideo);
  EncoderSpeedController::Config config =
      factory.GetSpeedConfig(640, 360, 3, field_trials_);
  EXPECT_THAT(config.speed_levels, SizeIs(12));
}

TEST_P(LibaomSpeedConfigFactoryTest, ScreenshareReducesLevels) {
  const TestParams& params = GetParam();
  LibaomSpeedConfigFactory factory(params.complexity,
                                   VideoCodecMode::kScreensharing);
  EncoderSpeedController::Config config =
      factory.GetSpeedConfig(1280, 720, 3, field_trials_);
  int expected_num_levels = std::max(1, params.expected_num_levels - 1);
  EXPECT_THAT(config.speed_levels, SizeIs(expected_num_levels));
}

struct ResolutionParams {
  int width;
  int height;
  int expected_start_index_offset;  // Offset from the last index
};

class LibaomSpeedConfigFactoryResolutionTest
    : public ::testing::TestWithParam<ResolutionParams> {
 public:
  LibaomSpeedConfigFactoryResolutionTest() : field_trials_("") {}

 protected:
  FieldTrials field_trials_;
};

INSTANTIATE_TEST_SUITE_P(All,
                         LibaomSpeedConfigFactoryResolutionTest,
                         ::testing::Values(ResolutionParams{320, 180, 1},
                                           ResolutionParams{640, 360, 1},
                                           ResolutionParams{1280, 720, 2},
                                           ResolutionParams{1920, 1080, 3},
                                           ResolutionParams{2560, 1440, 4}));

TEST_P(LibaomSpeedConfigFactoryResolutionTest, GetSpeedConfigStartSpeedIndex) {
  const ResolutionParams& params = GetParam();
  LibaomSpeedConfigFactory factory(VideoCodecComplexity::kComplexityMax,
                                   VideoCodecMode::kRealtimeVideo);
  EncoderSpeedController::Config config =
      factory.GetSpeedConfig(params.width, params.height, 3, field_trials_);
  int expected_index =
      std::max(0, static_cast<int>(config.speed_levels.size()) -
                      params.expected_start_index_offset);
  EXPECT_EQ(config.start_speed_index, expected_index);
}

TEST_F(LibaomSpeedConfigFactoryTest, TemporalLayerStripping) {
  LibaomSpeedConfigFactory factory(VideoCodecComplexity::kComplexityMax,
                                   VideoCodecMode::kRealtimeVideo);

  // 3 Temporal layers - no stripping
  EncoderSpeedController::Config config3tl =
      factory.GetSpeedConfig(640, 360, 3, field_trials_);
  EXPECT_TRUE(config3tl.speed_levels[0].middle_layer_speed.has_value());
  EXPECT_TRUE(config3tl.speed_levels[0].top_layer_speed.has_value());

  // 2 Temporal layers - middle layer stripped
  EncoderSpeedController::Config config2tl =
      factory.GetSpeedConfig(640, 360, 2, field_trials_);
  EXPECT_FALSE(config2tl.speed_levels[0].middle_layer_speed.has_value());
  EXPECT_TRUE(config2tl.speed_levels[0].top_layer_speed.has_value());

  // 1 Temporal layer - middle and top layers stripped
  EncoderSpeedController::Config config1tl =
      factory.GetSpeedConfig(640, 360, 1, field_trials_);
  EXPECT_FALSE(config1tl.speed_levels[0].middle_layer_speed.has_value());
  EXPECT_FALSE(config1tl.speed_levels[0].top_layer_speed.has_value());
}

TEST_F(LibaomSpeedConfigFactoryTest, DefaultPsnrProbingSettings) {
  LibaomSpeedConfigFactory factory(VideoCodecComplexity::kComplexityNormal,
                                   VideoCodecMode::kRealtimeVideo);
  EncoderSpeedController::Config config =
      factory.GetSpeedConfig(1280, 720, 3, field_trials_);
  ASSERT_TRUE(config.psnr_probing_settings.has_value());
  EXPECT_EQ(config.psnr_probing_settings->mode,
            EncoderSpeedController::Config::PsnrProbingSettings::Mode::
                kOnlyWhenProbing);
  EXPECT_EQ(config.psnr_probing_settings->sampling_interval,
            TimeDelta::Seconds(1));
}

TEST_F(LibaomSpeedConfigFactoryTest, PsnrProbingSettingsFromFieldTrial) {
  FieldTrials field_trials(
      "WebRTC-Video-CalculatePsnr/Enabled,sampling_interval:2000ms/");
  LibaomSpeedConfigFactory factory(VideoCodecComplexity::kComplexityNormal,
                                   VideoCodecMode::kRealtimeVideo);
  EncoderSpeedController::Config config =
      factory.GetSpeedConfig(1280, 720, 3, field_trials);
  ASSERT_TRUE(config.psnr_probing_settings.has_value());
  EXPECT_EQ(config.psnr_probing_settings->mode,
            EncoderSpeedController::Config::PsnrProbingSettings::Mode::
                kRegularBaseLayerSampling);
  EXPECT_EQ(config.psnr_probing_settings->sampling_interval,
            TimeDelta::Millis(2000));
}

}  // namespace
}  // namespace webrtc
