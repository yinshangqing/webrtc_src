// Copyright (c) 2025 The WebRTC project authors. All Rights Reserved.
//
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file in the root of the source
// tree. An additional intellectual property rights grant can be found
// in the file PATENTS.  All contributing project authors may
// be found in the AUTHORS file in the root of the source tree.

#include "modules/video_coding/codecs/av1/libaom_speed_config_factory.h"

#include <algorithm>

#include "api/video_codecs/encoder_speed_controller.h"
#include "rtc_base/experiments/psnr_experiment.h"
#include "rtc_base/logging.h"

namespace webrtc {

namespace {

// Speeds:          PSNR Gain Limit:    QP Limit
// 5x6x6x6          0.15                31
// 5x6x7x7          x                   30
// 5x6x8x10         x                   30
// 5x6x9x11         0.20                29
// 5x7x7x7          x                   29
// 7x7x8x8          x                   28
// 7x7x8x9          x                   28
// 7x7x10x10        x                   28
// 7x7x10x11        x                   27
// 7x7x11x11        x                   26
// 9x9x9x9          x                   26
// 7x9x9x11         x                   25
// 8x9x10x11        x                   25
// 9x10x11x11       x                   x
// 10x11x11x11      x                   x
//
// Speed are formatted as "KeyFrame x BaseLayer x MiddleLayer x TopLayer".

using PsnrGain =
    webrtc::EncoderSpeedController::Config::SpeedLevel::PsnrComparison;
constexpr int kNumLevels = 15;
EncoderSpeedController::Config::SpeedLevel kAllLevels[kNumLevels] = {
    {.key_frame_speed = 5,
     .base_layer_speed = 5,
     .middle_layer_speed = 6,
     .top_layer_speed = 6,
     .min_qp = 31,
     .min_psnr_gain = PsnrGain{.baseline_speed = 6, .psnr_threshold = 0.2}},
    {.key_frame_speed = 5,
     .base_layer_speed = 6,
     .middle_layer_speed = 7,
     .top_layer_speed = 7,
     .min_qp = 30,
     .min_psnr_gain = std::nullopt},
    {.key_frame_speed = 5,
     .base_layer_speed = 6,
     .middle_layer_speed = 8,
     .top_layer_speed = 10,
     .min_qp = 30,
     .min_psnr_gain = std::nullopt},
    {.key_frame_speed = 5,
     .base_layer_speed = 6,
     .middle_layer_speed = 9,
     .top_layer_speed = 11,
     .min_qp = 29,
     .min_psnr_gain = PsnrGain{.baseline_speed = 7, .psnr_threshold = 0.25}},
    {.key_frame_speed = 5,
     .base_layer_speed = 7,
     .middle_layer_speed = 7,
     .top_layer_speed = 7,
     .min_qp = 29,
     .min_psnr_gain = std::nullopt},
    {.key_frame_speed = 7,
     .base_layer_speed = 7,
     .middle_layer_speed = 8,
     .top_layer_speed = 8,
     .min_qp = 28,
     .min_psnr_gain = std::nullopt},
    {.key_frame_speed = 7,
     .base_layer_speed = 7,
     .middle_layer_speed = 8,
     .top_layer_speed = 9,
     .min_qp = 28,
     .min_psnr_gain = std::nullopt},
    {.key_frame_speed = 7,
     .base_layer_speed = 7,
     .middle_layer_speed = 10,
     .top_layer_speed = 10,
     .min_qp = 28,
     .min_psnr_gain = std::nullopt},
    {.key_frame_speed = 7,
     .base_layer_speed = 7,
     .middle_layer_speed = 10,
     .top_layer_speed = 11,
     .min_qp = 27,
     .min_psnr_gain = std::nullopt},
    {.key_frame_speed = 7,
     .base_layer_speed = 7,
     .middle_layer_speed = 11,
     .top_layer_speed = 11,
     .min_qp = 26,
     .min_psnr_gain = std::nullopt},
    {.key_frame_speed = 9,
     .base_layer_speed = 9,
     .middle_layer_speed = 9,
     .top_layer_speed = 9,
     .min_qp = 26,
     .min_psnr_gain = std::nullopt},
    {.key_frame_speed = 7,
     .base_layer_speed = 9,
     .middle_layer_speed = 9,
     .top_layer_speed = 11,
     .min_qp = 25,
     .min_psnr_gain = std::nullopt},
    {.key_frame_speed = 8,
     .base_layer_speed = 9,
     .middle_layer_speed = 10,
     .top_layer_speed = 11,
     .min_qp = 25,
     .min_psnr_gain = std::nullopt},
    {.key_frame_speed = 9,
     .base_layer_speed = 10,
     .middle_layer_speed = 11,
     .top_layer_speed = 11,
     .min_qp = std::nullopt,
     .min_psnr_gain = std::nullopt},
    {.key_frame_speed = 10,
     .base_layer_speed = 11,
     .middle_layer_speed = 11,
     .top_layer_speed = 11,
     .min_qp = std::nullopt,
     .min_psnr_gain = std::nullopt}};

EncoderSpeedController::Config::SpeedLevel MaybeStripLevel(
    const EncoderSpeedController::Config::SpeedLevel& level,
    int num_temporal_layers) {
  EncoderSpeedController::Config::SpeedLevel updated_level = level;
  if (num_temporal_layers < 3) {
    updated_level.middle_layer_speed = std::nullopt;
  }
  if (num_temporal_layers < 2) {
    updated_level.top_layer_speed = std::nullopt;
  }
  return updated_level;
}

bool HasSameSpeeds(const EncoderSpeedController::Config::SpeedLevel& a,
                   const EncoderSpeedController::Config::SpeedLevel& b) {
  return a.base_layer_speed == b.base_layer_speed &&
         a.middle_layer_speed == b.middle_layer_speed &&
         a.top_layer_speed == b.top_layer_speed;
}

void AddSpeedLevels(int num_levels,
                    int num_temporal_layers,
                    EncoderSpeedController::Config& config) {
  config.speed_levels.reserve(num_levels);
  for (int i = kNumLevels - 1; i >= kNumLevels - num_levels; --i) {
    if (i == kNumLevels - 1 ||
        !HasSameSpeeds(kAllLevels[i], config.speed_levels.back())) {
      config.speed_levels.push_back(
          MaybeStripLevel(kAllLevels[i], num_temporal_layers));
    }
  }

  std::reverse(config.speed_levels.begin(), config.speed_levels.end());
}

}  // namespace

LibaomSpeedConfigFactory::LibaomSpeedConfigFactory(
    VideoCodecComplexity complexity,
    VideoCodecMode mode)
    : complexity_(complexity), mode_(mode) {}

EncoderSpeedController::Config LibaomSpeedConfigFactory::GetSpeedConfig(
    int width,
    int height,
    int num_temporal_layers,
    const FieldTrialsView& field_trials) {
  EncoderSpeedController::Config config;
  int num_levels = 0;
  switch (complexity_) {
    case VideoCodecComplexity::kComplexityLow:
      // Level 9x10x11x11 and up.
      num_levels = 2;
      break;
    case VideoCodecComplexity::kComplexityNormal:
      // Level 8x9x10x11 and up.
      num_levels = 3;
      break;
    case VideoCodecComplexity::kComplexityHigh:
      // Level 7x7x10x10 and up.
      num_levels = 8;
      break;
    case VideoCodecComplexity::kComplexityHigher:
      // Level 5x6x8x10 and up (< 720p, 5x7x7x7 otherwise)
      if (width * height < 1280 * 720) {  // Corrected condition
        num_levels = 12;
      } else {
        num_levels = 10;
      }
      break;
    case VideoCodecComplexity::kComplexityMax:
      // All levels.
      num_levels = kNumLevels;
      break;
  }

  if (mode_ == VideoCodecMode::kScreensharing) {
    num_levels = std::max(1, num_levels - 1);
  }

  AddSpeedLevels(num_levels, num_temporal_layers, config);

  // Don't cap speed based on resolution - only adjust the start value.
  const int num_pixels = width * height;
  const int available_speed_levels = config.speed_levels.size();
  if (num_pixels > 1920 * 1080) {
    config.start_speed_index = std::max(available_speed_levels - 4, 0);
  } else if (num_pixels > 1280 * 720) {
    config.start_speed_index = std::max(available_speed_levels - 3, 0);
  } else if (num_pixels > 640 * 360) {
    config.start_speed_index = std::max(available_speed_levels - 2, 0);
  } else {
    config.start_speed_index = std::max(available_speed_levels - 1, 0);
  }

  PsnrExperiment psnr_experiment(field_trials);
  if (psnr_experiment.IsEnabled()) {
    config.psnr_probing_settings = {
        .mode = EncoderSpeedController::Config::PsnrProbingSettings::Mode::
            kRegularBaseLayerSampling,
        .sampling_interval = psnr_experiment.SamplingInterval(),
        .average_base_layer_ratio = 1.0 / num_temporal_layers};
  } else {
    config.psnr_probing_settings = {
        .mode = EncoderSpeedController::Config::PsnrProbingSettings::Mode::
            kOnlyWhenProbing,
        .sampling_interval = TimeDelta::Seconds(1),
        .average_base_layer_ratio = 1.0 / num_temporal_layers};
  }

  return config;
}

}  // namespace webrtc
