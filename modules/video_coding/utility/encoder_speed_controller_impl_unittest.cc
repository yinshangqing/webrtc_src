/*
 *  Copyright (c) 2025 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "modules/video_coding/utility/encoder_speed_controller_impl.h"

#include "api/units/timestamp.h"
#include "api/video_codecs/encoder_speed_controller.h"
#include "test/gmock.h"
#include "test/gtest.h"

using ::testing::Eq;

namespace webrtc {
namespace {
constexpr TimeDelta kFrameInterval = TimeDelta::Seconds(1.0 / 30.0);

EncoderSpeedController::Config GetDefaultConfig() {
  EncoderSpeedController::Config config;
  config.speed_levels = {{.key_frame_speed = 5, .base_layer_speed = 5},
                         {.key_frame_speed = 6, .base_layer_speed = 6},
                         {.key_frame_speed = 7, .base_layer_speed = 7}};
  config.start_speed_index = 1;
  return config;
}
}  // namespace

TEST(EncoderSpeedControllerTest, CreateFailsWithEmptySpeedLevels) {
  EncoderSpeedController::Config config;
  config.speed_levels = {};
  EXPECT_EQ(EncoderSpeedController::Create(config, kFrameInterval), nullptr);
}

TEST(EncoderSpeedControllerTest, CreateFailsWithInvalidStartSpeedIndex) {
  EncoderSpeedController::Config config;
  config.speed_levels = {{.key_frame_speed = 5, .base_layer_speed = 5}};
  config.start_speed_index = -1;  // Invalid index

  EXPECT_EQ(EncoderSpeedController::Create(config, kFrameInterval), nullptr);

  config.start_speed_index = 1;
  EXPECT_EQ(EncoderSpeedController::Create(config, kFrameInterval), nullptr);
}

TEST(EncoderSpeedControllerTest, CreateFailsWithInvalidFrameInterval) {
  EncoderSpeedController::Config config = GetDefaultConfig();
  EXPECT_EQ(EncoderSpeedController::Create(config, TimeDelta::Zero()), nullptr);
  EXPECT_EQ(EncoderSpeedController::Create(config, TimeDelta::Millis(-1)),
            nullptr);
  EXPECT_EQ(EncoderSpeedController::Create(config, TimeDelta::PlusInfinity()),
            nullptr);
}

TEST(EncoderSpeedControllerTest, CreateFailsWithMiddleLayerWithoutTopLayer) {
  EncoderSpeedController::Config config;
  config.speed_levels = {
      {.key_frame_speed = 5,
       .base_layer_speed = 5,
       .middle_layer_speed = 5,
       .top_layer_speed = std::nullopt}};  // Middle layer present, no top layer
  config.start_speed_index = 0;
  EXPECT_EQ(EncoderSpeedController::Create(config, kFrameInterval), nullptr);
}

TEST(EncoderSpeedControllerTest, CreateFailsWithInvalidPsnrSamplingInterval) {
  EncoderSpeedController::Config config = GetDefaultConfig();
  config.start_speed_index = 0;
  config.psnr_probing_settings =
      EncoderSpeedController::Config::PsnrProbingSettings{
          .sampling_interval = TimeDelta::PlusInfinity()};
  EXPECT_EQ(EncoderSpeedController::Create(config, kFrameInterval), nullptr);

  config.psnr_probing_settings =
      EncoderSpeedController::Config::PsnrProbingSettings{
          .sampling_interval = TimeDelta::Millis(-1)};
  EXPECT_EQ(EncoderSpeedController::Create(config, kFrameInterval), nullptr);
}

TEST(EncoderSpeedControllerTest, CreateFailsWithInconsistentTemporalLayers) {
  EncoderSpeedController::Config config;
  config.speed_levels = {
      {.key_frame_speed = 5, .base_layer_speed = 5},  // 1 temporal layer
      {.key_frame_speed = 6,
       .base_layer_speed = 6,
       .middle_layer_speed = 7}};  // 2 temporal layers
  config.start_speed_index = 0;    // Start at the first level

  // Expect failure due to inconsistent temporal layer configurations
  EXPECT_EQ(EncoderSpeedController::Create(config, kFrameInterval), nullptr);

  config.start_speed_index = 1;
  EXPECT_EQ(EncoderSpeedController::Create(config, kFrameInterval), nullptr);
}

TEST(EncoderSpeedControllerTest, GetEncodeSettingsBaseLayers) {
  EncoderSpeedController::Config config = GetDefaultConfig();
  auto controller = EncoderSpeedController::Create(config, kFrameInterval);
  ASSERT_NE(controller, nullptr);

  EncoderSpeedController::FrameEncodingInfo frame_info = {
      .frame_type = EncoderSpeedController::FrameType::kBaseLayer,
      .timestamp = Timestamp::Millis(0)};

  // Starts at index 1 (speed 6)
  EXPECT_EQ(controller->GetEncodeSettings(frame_info).speed, 6);

  // Simulate high encode time to increase speed
  for (int i = 0; i < 10; ++i) {
    controller->OnEncodedFrame({.speed = 6,
                                .encode_time = kFrameInterval * 2,
                                .qp = 30,
                                .frame_info = frame_info},
                               std::nullopt);
  }
  // Speed should increase to 7
  EXPECT_EQ(controller->GetEncodeSettings(frame_info).speed, 7);

  // Simulate low encode time to decrease speed
  for (int i = 0; i < 20; ++i) {
    controller->OnEncodedFrame({.speed = 7,
                                .encode_time = kFrameInterval / 10,
                                .qp = 30,
                                .frame_info = frame_info},
                               std::nullopt);
  }
  // Speed should decrease to 6
  EXPECT_EQ(controller->GetEncodeSettings(frame_info).speed, 6);
}

TEST(EncoderSpeedControllerTest, GetEncodeSettingsKeyFrame) {
  EncoderSpeedController::Config config = GetDefaultConfig();
  auto controller = EncoderSpeedController::Create(config, kFrameInterval);
  ASSERT_NE(controller, nullptr);

  EncoderSpeedController::FrameEncodingInfo frame_info = {
      .frame_type = EncoderSpeedController::FrameType::kKeyFrame,
      .timestamp = Timestamp::Millis(0)};

  EXPECT_EQ(controller->GetEncodeSettings(frame_info).speed, 6);
}

TEST(EncoderSpeedControllerTest, GetEncodeSettingsWithTemporalLayers) {
  EncoderSpeedController::Config config;
  config.speed_levels = {{.key_frame_speed = 5,
                          .base_layer_speed = 5,
                          .middle_layer_speed = 6,
                          .top_layer_speed = 7},
                         {.key_frame_speed = 6,
                          .base_layer_speed = 6,
                          .middle_layer_speed = 7,
                          .top_layer_speed = 8}};
  config.start_speed_index = 0;
  auto controller = EncoderSpeedController::Create(config, kFrameInterval);
  ASSERT_NE(controller, nullptr);

  EncoderSpeedController::FrameEncodingInfo frame_info = {
      .timestamp = Timestamp::Millis(0)};

  frame_info.frame_type = EncoderSpeedController::FrameType::kBaseLayer;
  EXPECT_EQ(controller->GetEncodeSettings(frame_info).speed, 5);

  frame_info.frame_type = EncoderSpeedController::FrameType::kMiddleLayer;
  EXPECT_EQ(controller->GetEncodeSettings(frame_info).speed, 6);

  frame_info.frame_type = EncoderSpeedController::FrameType::kTopLayer;
  EXPECT_EQ(controller->GetEncodeSettings(frame_info).speed, 7);
}

TEST(EncoderSpeedControllerTest, StaysAtMaxSpeed) {
  EncoderSpeedController::Config config = GetDefaultConfig();
  config.start_speed_index = 2;  // Start at max speed
  auto controller = EncoderSpeedController::Create(config, kFrameInterval);
  ASSERT_NE(controller, nullptr);

  EncoderSpeedController::FrameEncodingInfo frame_info = {
      .frame_type = EncoderSpeedController::FrameType::kBaseLayer,
      .timestamp = Timestamp::Millis(0)};

  for (int i = 0; i < 20; ++i) {
    controller->OnEncodedFrame(
        {.speed = 7,
         .encode_time = kFrameInterval * 2,  // High encode time
         .qp = 30,
         .frame_info = frame_info},
        std::nullopt);
  }

  EXPECT_EQ(controller->GetEncodeSettings(frame_info).speed,
            7);  // Still at max speed
}

TEST(EncoderSpeedControllerTest, StaysAtMinSpeed) {
  EncoderSpeedController::Config config = GetDefaultConfig();
  config.start_speed_index = 0;  // Start at min speed
  auto controller = EncoderSpeedController::Create(config, kFrameInterval);
  ASSERT_NE(controller, nullptr);

  EncoderSpeedController::FrameEncodingInfo frame_info = {
      .frame_type = EncoderSpeedController::FrameType::kBaseLayer,
      .timestamp = Timestamp::Millis(0)};

  for (int i = 0; i < 20; ++i) {
    controller->OnEncodedFrame(
        {.speed = 5,
         .encode_time = kFrameInterval / 10,  // Low encode time
         .qp = 30,
         .frame_info = frame_info},
        std::nullopt);
  }

  EXPECT_EQ(controller->GetEncodeSettings(frame_info).speed,
            5);  // Still at min speed
}

TEST(EncoderSpeedControllerTest, IncreasesSpeedOnLowQp) {
  EncoderSpeedController::Config config = GetDefaultConfig();
  config.speed_levels[1].min_qp = 20;
  config.start_speed_index = 1;
  auto controller = EncoderSpeedController::Create(config, kFrameInterval);
  ASSERT_NE(controller, nullptr);

  EncoderSpeedController::FrameEncodingInfo frame_info = {
      .frame_type = EncoderSpeedController::FrameType::kBaseLayer,
      .timestamp = Timestamp::Millis(0)};

  EXPECT_EQ(controller->GetEncodeSettings(frame_info).speed, 6);

  // Simulate low QP, normal encode time
  for (int i = 0; i < 20; ++i) {
    controller->OnEncodedFrame({.speed = 6,
                                .encode_time = kFrameInterval * 0.6,
                                .qp = 10,
                                .frame_info = frame_info},
                               std::nullopt);
  }
  // Speed should increase to 7 due to low QP
  EXPECT_EQ(controller->GetEncodeSettings(frame_info).speed, 7);
}

TEST(EncoderSpeedControllerTest, DoesNotDecreaseSpeedIfQpIsTooLow) {
  EncoderSpeedController::Config config = GetDefaultConfig();
  config.speed_levels[0].min_qp = 20;  // Min QP for speed 5 is 20
  config.start_speed_index = 1;
  auto controller = EncoderSpeedController::Create(config, kFrameInterval);
  ASSERT_NE(controller, nullptr);

  EncoderSpeedController::FrameEncodingInfo frame_info = {
      .frame_type = EncoderSpeedController::FrameType::kBaseLayer,
      .timestamp = Timestamp::Millis(0)};

  EXPECT_EQ(controller->GetEncodeSettings(frame_info).speed, 6);

  // Simulate low encode time but also low QP
  for (int i = 0; i < 20; ++i) {
    controller->OnEncodedFrame({.speed = 6,
                                .encode_time = kFrameInterval / 10,
                                .qp = 10,
                                .frame_info = frame_info},
                               std::nullopt);
  }
  // Speed should NOT decrease to 5 because QP is below the next level's min_qp
  EXPECT_EQ(controller->GetEncodeSettings(frame_info).speed, 6);
}

// Tests for PSNR Probing
constexpr TimeDelta kPsnrSamplingInterval = TimeDelta::Millis(500);

EncoderSpeedController::Config GetPsnrConfig() {
  EncoderSpeedController::Config config;
  config.speed_levels = {
      {.key_frame_speed = 4,
       .base_layer_speed = 4,
       .min_psnr_gain = {{.baseline_speed = 5, .psnr_threshold = 1.0}}},
      {.key_frame_speed = 5, .base_layer_speed = 5}};
  config.start_speed_index = 1;
  config.psnr_probing_settings =
      EncoderSpeedController::Config::PsnrProbingSettings{
          .mode = EncoderSpeedController::Config::PsnrProbingSettings::Mode::
              kRegularBaseLayerSampling,
          .sampling_interval = kPsnrSamplingInterval,
          .average_base_layer_ratio = 0.25};
  return config;
}

TEST(EncoderSpeedControllerTest, PsnrProbeRequested) {
  EncoderSpeedController::Config config = GetPsnrConfig();
  auto controller = EncoderSpeedController::Create(config, kFrameInterval);
  ASSERT_NE(controller, nullptr);

  EncoderSpeedController::FrameEncodingInfo frame_info = {
      .frame_type = EncoderSpeedController::FrameType::kBaseLayer,
      .timestamp = Timestamp::Millis(0)};

  // Initial state: No probe
  auto settings = controller->GetEncodeSettings(frame_info);
  EXPECT_EQ(settings.speed, 5);
  EXPECT_FALSE(settings.baseline_comparison_speed.has_value());
  EXPECT_TRUE(settings.calculate_psnr);

  // Simulate conditions to trigger a probe desire
  for (int i = 0; i < 20; ++i) {
    controller->OnEncodedFrame({.speed = 5,
                                .encode_time = kFrameInterval / 10,
                                .qp = 30,
                                .frame_info = frame_info},
                               std::nullopt);
  }

  // Advance time to trigger sampling
  frame_info.timestamp += kPsnrSamplingInterval;
  settings = controller->GetEncodeSettings(frame_info);
  EXPECT_EQ(settings.speed, 4);  // Probe speed
  ASSERT_TRUE(settings.baseline_comparison_speed.has_value());
  EXPECT_EQ(settings.baseline_comparison_speed.value(), 5);  // Baseline speed
  EXPECT_TRUE(settings.calculate_psnr);

  // OnEncodedFrame updates last_psnr_probe_, so no probe/PSNR on the next
  // frame.
  controller->OnEncodedFrame(
      {.speed = 4,
       .encode_time = kFrameInterval,
       .qp = 25,
       .psnr = 35.0,
       .frame_info = frame_info},
      EncoderSpeedController::EncodeResults{.speed = 5,
                                            .encode_time = kFrameInterval,
                                            .qp = 28,
                                            .psnr = 33.0,
                                            .frame_info = frame_info});
  frame_info.timestamp += kFrameInterval;
  settings = controller->GetEncodeSettings(frame_info);
  EXPECT_EQ(settings.speed, 4);  // Speed was decreased
  EXPECT_FALSE(settings.baseline_comparison_speed.has_value());
  EXPECT_FALSE(settings.calculate_psnr);

  // Advance time beyond the sampling interval to trigger regular sampling.
  frame_info.timestamp += kPsnrSamplingInterval;
  settings = controller->GetEncodeSettings(frame_info);
  EXPECT_EQ(settings.speed, 4);
  EXPECT_FALSE(settings.baseline_comparison_speed.has_value());
  EXPECT_TRUE(settings.calculate_psnr);  // Regular sampling is due.
}

TEST(EncoderSpeedControllerTest, PsnrProbeDecreasesSpeed) {
  EncoderSpeedController::Config config = GetPsnrConfig();
  auto controller = EncoderSpeedController::Create(config, kFrameInterval);
  ASSERT_NE(controller, nullptr);

  EncoderSpeedController::FrameEncodingInfo frame_info = {
      .frame_type = EncoderSpeedController::FrameType::kBaseLayer,
      .timestamp = Timestamp::Millis(0)};

  // Trigger probe desire
  for (int i = 0; i < 20; ++i) {
    controller->OnEncodedFrame({.speed = 5,
                                .encode_time = kFrameInterval / 10,
                                .qp = 30,
                                .frame_info = frame_info},
                               std::nullopt);
  }

  frame_info.timestamp += kPsnrSamplingInterval;
  auto settings = controller->GetEncodeSettings(frame_info);
  EXPECT_TRUE(settings.calculate_psnr);

  // Report probe results - Sufficient gain
  controller->OnEncodedFrame(
      {.speed = 4,
       .encode_time = kFrameInterval,
       .qp = 25,
       .psnr = 35.0,
       .frame_info = frame_info},
      EncoderSpeedController::EncodeResults{.speed = 5,
                                            .encode_time = kFrameInterval,
                                            .qp = 28,
                                            .psnr = 33.0,
                                            .frame_info = frame_info});

  // Speed should decrease to 4
  EXPECT_EQ(controller->GetEncodeSettings(frame_info).speed, 4);
}

TEST(EncoderSpeedControllerTest, PsnrProbeDoesNotDecreaseSpeed) {
  EncoderSpeedController::Config config = GetPsnrConfig();
  auto controller = EncoderSpeedController::Create(config, kFrameInterval);
  ASSERT_NE(controller, nullptr);

  EncoderSpeedController::FrameEncodingInfo frame_info = {
      .frame_type = EncoderSpeedController::FrameType::kBaseLayer,
      .timestamp = Timestamp::Millis(0)};

  // Trigger probe desire
  for (int i = 0; i < 20; ++i) {
    controller->OnEncodedFrame({.speed = 5,
                                .encode_time = kFrameInterval / 10,
                                .qp = 30,
                                .frame_info = frame_info},
                               std::nullopt);
  }

  frame_info.timestamp += kPsnrSamplingInterval;
  auto settings = controller->GetEncodeSettings(frame_info);
  EXPECT_TRUE(settings.calculate_psnr);

  // Report probe results - Insufficient gain
  controller->OnEncodedFrame(
      {.speed = 4,
       .encode_time = kFrameInterval,
       .qp = 25,
       .psnr = 33.5,
       .frame_info = frame_info},
      EncoderSpeedController::EncodeResults{.speed = 5,
                                            .encode_time = kFrameInterval,
                                            .qp = 28,
                                            .psnr = 33.0,
                                            .frame_info = frame_info});

  // Speed should remain 5
  EXPECT_EQ(controller->GetEncodeSettings(frame_info).speed, 5);
}

TEST(EncoderSpeedControllerTest, PsnrProbeIgnoresStaleResults) {
  EncoderSpeedController::Config config = GetPsnrConfig();
  auto controller = EncoderSpeedController::Create(config, kFrameInterval);
  ASSERT_NE(controller, nullptr);

  EncoderSpeedController::FrameEncodingInfo frame_info = {
      .frame_type = EncoderSpeedController::FrameType::kBaseLayer,
      .timestamp = Timestamp::Millis(0)};

  // Trigger probe desire
  for (int i = 0; i < 20; ++i) {
    controller->OnEncodedFrame({.speed = 5,
                                .encode_time = kFrameInterval / 10,
                                .qp = 30,
                                .frame_info = frame_info},
                               std::nullopt);
  }

  frame_info.timestamp += kPsnrSamplingInterval;
  auto settings = controller->GetEncodeSettings(frame_info);

  EXPECT_TRUE(settings.calculate_psnr);

  // Report probe results - Sufficient gain, but speeds are wrong
  controller->OnEncodedFrame(
      {.speed = 3,
       .encode_time = kFrameInterval,
       .qp = 25,
       .psnr = 35.0,
       .frame_info = frame_info},  // Wrong speed
      EncoderSpeedController::EncodeResults{.speed = 5,
                                            .encode_time = kFrameInterval,
                                            .qp = 28,
                                            .psnr = 33.0,
                                            .frame_info = frame_info});

  // Speed should remain 5
  EXPECT_EQ(controller->GetEncodeSettings(frame_info).speed, 5);
}

TEST(EncoderSpeedControllerTest, PsnrGainRecheckTriggered) {
  EncoderSpeedController::Config config = GetPsnrConfig();
  // Set a very small recheck factor to trigger recheck quickly.
  constexpr int kPsnrGainRecheckingFactor = 2;
  config.psnr_probing_settings->sampling_interval = kPsnrSamplingInterval;
  config.start_speed_index = 0;  // Start at the lower speed

  auto controller = EncoderSpeedController::Create(config, kFrameInterval);
  ASSERT_NE(controller, nullptr);

  EncoderSpeedController::FrameEncodingInfo frame_info = {
      .frame_type = EncoderSpeedController::FrameType::kBaseLayer,
      .timestamp = Timestamp::Millis(0)};

  // Trigger a PSNR probe to set the last_psnr_gain_check_
  for (int i = 0; i < 20; ++i) {
    controller->OnEncodedFrame({.speed = 5,
                                .encode_time = kFrameInterval / 10,
                                .qp = 30,
                                .frame_info = frame_info},
                               std::nullopt);
  }

  frame_info.timestamp += kPsnrSamplingInterval;
  auto settings = controller->GetEncodeSettings(frame_info);
  ASSERT_TRUE(settings.calculate_psnr);
  // Report high gain to stay at speed 4.
  controller->OnEncodedFrame(
      {.speed = 4,
       .encode_time = kFrameInterval,
       .qp = 25,
       .psnr = 35.0,
       .frame_info = frame_info},
      EncoderSpeedController::EncodeResults{.speed = 5,
                                            .encode_time = kFrameInterval,
                                            .qp = 28,
                                            .psnr = 33.0,
                                            .frame_info = frame_info});
  // Speed is 4.

  // Advance time enough to trigger a recheck
  frame_info.timestamp += kPsnrSamplingInterval * kPsnrGainRecheckingFactor;

  settings = controller->GetEncodeSettings(frame_info);
  EXPECT_EQ(settings.speed, 4);
  ASSERT_FALSE(settings.baseline_comparison_speed.has_value());
  EXPECT_TRUE(settings.calculate_psnr);
}

TEST(EncoderSpeedControllerTest, PsnrProbeOnlyWhenProbingMode) {
  EncoderSpeedController::Config config = GetPsnrConfig();
  config.psnr_probing_settings->mode = EncoderSpeedController::Config::
      PsnrProbingSettings::Mode::kOnlyWhenProbing;
  auto controller = EncoderSpeedController::Create(config, kFrameInterval);
  ASSERT_NE(controller, nullptr);

  EncoderSpeedController::FrameEncodingInfo frame_info = {
      .frame_type = EncoderSpeedController::FrameType::kBaseLayer,
      .timestamp = Timestamp::Millis(0)};

  // Advance time, but no probe should be triggered yet.
  frame_info.timestamp += kPsnrSamplingInterval * 2;
  auto settings = controller->GetEncodeSettings(frame_info);
  EXPECT_FALSE(settings.calculate_psnr);

  // Simulate conditions to trigger a probe desire
  for (int i = 0; i < 20; ++i) {
    controller->OnEncodedFrame({.speed = 5,
                                .encode_time = kFrameInterval / 10,
                                .qp = 30,
                                .frame_info = frame_info},
                               std::nullopt);
  }

  // Now a probe should be requested.
  frame_info.timestamp += kFrameInterval;
  settings = controller->GetEncodeSettings(frame_info);
  EXPECT_TRUE(settings.calculate_psnr);
  EXPECT_EQ(settings.speed, config.speed_levels[0].base_layer_speed);
  EXPECT_EQ(settings.baseline_comparison_speed.value(),
            config.speed_levels[1].base_layer_speed);
}

TEST(EncoderSpeedControllerTest, PsnrProbeSkippedForRepeatFrame) {
  EncoderSpeedController::Config config = GetPsnrConfig();
  auto controller = EncoderSpeedController::Create(config, kFrameInterval);
  ASSERT_NE(controller, nullptr);

  EncoderSpeedController::FrameEncodingInfo frame_info = {
      .frame_type = EncoderSpeedController::FrameType::kBaseLayer,
      .timestamp = Timestamp::Millis(0),
      .is_repeat_frame = false};

  // Simulate conditions to trigger a probe desire
  for (int i = 0; i < 20; ++i) {
    controller->OnEncodedFrame({.speed = 5,
                                .encode_time = kFrameInterval / 10,
                                .qp = 30,
                                .frame_info = frame_info},
                               std::nullopt);
  }

  // Advance time to trigger sampling
  frame_info.timestamp += kPsnrSamplingInterval;
  // Set frame as repeat
  frame_info.is_repeat_frame = true;
  auto settings = controller->GetEncodeSettings(frame_info);
  EXPECT_FALSE(settings.calculate_psnr);
  EXPECT_EQ(settings.speed, 5);
  EXPECT_FALSE(settings.baseline_comparison_speed.has_value());
}

TEST(EncoderSpeedControllerTest, PsnrProbeTriggeredOnKeyFrame) {
  EncoderSpeedController::Config config = GetPsnrConfig();
  auto controller = EncoderSpeedController::Create(config, kFrameInterval);
  ASSERT_NE(controller, nullptr);

  EncoderSpeedController::FrameEncodingInfo frame_info = {
      .frame_type = EncoderSpeedController::FrameType::kKeyFrame,
      .timestamp = Timestamp::Millis(0)};

  // Simulate conditions to trigger a probe desire
  for (int i = 0; i < 20; ++i) {
    controller->OnEncodedFrame({.speed = 5,
                                .encode_time = kFrameInterval / 10,
                                .qp = 30,
                                .frame_info = frame_info},
                               std::nullopt);
  }

  // Advance time to trigger sampling
  frame_info.timestamp += kPsnrSamplingInterval;
  auto settings = controller->GetEncodeSettings(frame_info);
  EXPECT_TRUE(settings.calculate_psnr);
  EXPECT_EQ(settings.speed,
            config.speed_levels[0].key_frame_speed);  // Probe speed
  ASSERT_TRUE(settings.baseline_comparison_speed.has_value());
  EXPECT_EQ(settings.baseline_comparison_speed.value(),
            config.speed_levels[1].base_layer_speed);  // Baseline speed
}
}  // namespace webrtc
