/*
 *  Copyright (c) 2026 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "absl/cleanup/cleanup.h"
#include "api/audio_codecs/audio_decoder.h"
#include "api/audio_codecs/opus/audio_encoder_opus_config.h"
#include "api/environment/environment.h"
#include "api/environment/environment_factory.h"
#include "modules/audio_coding/codecs/opus/audio_decoder_opus.h"
#include "modules/audio_coding/codecs/opus/audio_encoder_opus.h"
#include "modules/audio_coding/codecs/opus/opus_interface.h"
#include "rtc_base/buffer.h"
#include "rtc_base/byte_order.h"
#include "rtc_base/logging.h"
#include "rtc_base/numerics/safe_conversions.h"
#include "rtc_base/random.h"
#include "test/gtest.h"

// This file tests the embedding of custom timestamps in Opus payloads using
// the extension formatting specified in draft-ietf-mlcodec-opus-extension-02.
//
// SDP Negotiation Summary:
// To use this extension (e.g., ID 32 for 'loopback-ts') in an application,
// support must be negotiated via SDP fmtp parameters:
// - 'extensions=32': Signals receiver support for extension ID 32.
// - 'sprop-extensions=32': Signals sender intent to use extension ID 32.
// - 'ext32-loopback-ts=1': Custom parameter specific to extension 32.
//
// Example SDP line:
// a=fmtp:111 extensions=32;ext32-loopback-ts=1
//
// Unknown or non-negotiated extensions must be ignored by the receiver.
namespace webrtc {
namespace {

class WhiteNoiseGenerator {
 public:
  explicit WhiteNoiseGenerator(double amplitude_dbfs)
      : amplitude_(
            saturated_cast<int16_t>(std::pow(10, amplitude_dbfs / 20) *
                                    std::numeric_limits<int16_t>::max())),
        random_generator_(42) {}

  void GenerateNextFrame(std::span<int16_t> frame) {
    for (size_t i = 0; i < frame.size(); ++i) {
      frame[i] = saturated_cast<int16_t>(
          random_generator_.Rand(-amplitude_, amplitude_));
    }
  }

 private:
  const int32_t amplitude_;
  Random random_generator_;
};

// Constants for Opus packet framing and extension formatting according to
// draft-ietf-mlcodec-opus-extension-02.

// Opus TOC byte code masks.
// https://www.rfc-editor.org/rfc/rfc6716.html#section-3.1
constexpr uint8_t kOpusCodeMask = 0x03;
constexpr uint8_t kOpusCode0Bits = 0x00;
constexpr uint8_t kOpusCode3Bits = 0x03;

// Flags for the byte following TOC in Code 3 packets (signaling VBR, padding,
// and frame count).
constexpr uint8_t kOpusPaddingFlag = 0x40;

// Custom extension ID for timestamp.
// draft-ietf-mlcodec-opus-extension specifies IDs 3-31 for short extensions
// (length 0-1 bytes implied) and 32-127 for long extensions (explicit length).
constexpr int kTimestampExtensionId = 32;

struct ExtensionPayload {
  int64_t timestamp;
  int32_t delta_duration;
};
// Ensure size is exactly 12 bytes, avoiding struct padding.
constexpr size_t kExtensionPayloadSize = sizeof(int64_t) + sizeof(int32_t);

// Helper to wrap a standard Opus packet (Code 0) into a Code 3 packet with
// padding containing a timestamp.
// From https://www.rfc-editor.org/rfc/rfc6716.html :
// * Code 0: One Frame in the Packet
// * Code 1: Two Frames in the Packet, Each with Equal Compressed Size
// * Code 2: Two Frames in the Packet, with Different Compressed Sizes
// * Code 3: A Signaled Number of Frames in the Packet
// This follows the extension formatting specified in
// draft-ietf-mlcodec-opus-extension.
bool WrapWithTimestampExtension(std::span<const uint8_t> src,
                                const ExtensionPayload& payload,
                                std::span<uint8_t> dst,
                                size_t& dst_len) {
  if (src.empty())
    return false;

  const uint8_t toc = (src[0] & kOpusCodeMask);
  if (toc != kOpusCode0Bits) {
    // TODO(tommi): Could perhaps extend existing payload.
    return false;
  }

  size_t padding_len = 1 + kExtensionPayloadSize;
  size_t required_len = src.size() + 2 + padding_len;

  if (dst.size() < required_len)
    return false;

  dst[0] = (src[0] & ~kOpusCodeMask) | kOpusCode3Bits;
  dst[1] = kOpusPaddingFlag | 0x01;
  dst[2] = static_cast<uint8_t>(padding_len);

  std::copy(src.begin() + 1, src.end(), dst.begin() + 3);

  size_t padding_offset = 3 + src.size() - 1;
  dst[padding_offset] = (kTimestampExtensionId << 1) | 0;

  uint8_t payload_bytes[kExtensionPayloadSize];
  int64_t network_timestamp = HostToNetwork64(payload.timestamp);
  int32_t network_delta = HostToNetwork32(payload.delta_duration);

  std::span<uint8_t> payload_span(payload_bytes);
  memcpy(payload_span.subspan(0, sizeof(network_timestamp)).data(),
         &network_timestamp, sizeof(network_timestamp));
  memcpy(payload_span.subspan(sizeof(network_timestamp), sizeof(network_delta))
             .data(),
         &network_delta, sizeof(network_delta));

  std::copy(payload_span.begin(), payload_span.end(),
            dst.begin() + padding_offset + 1);

  dst_len = required_len;
  return true;
}

// Helper to parse the timestamp extension from a Code 3 packet.
// This follows the extension formatting specified in
// draft-ietf-mlcodec-opus-extension.
bool ParseTimestampExtension(std::span<const uint8_t> src,
                             ExtensionPayload& payload) {
  if (src.size() < 3)
    return false;

  const uint8_t toc = (src[0] & kOpusCodeMask);
  if (toc != kOpusCode3Bits) {
    RTC_LOG(LS_INFO) << "toc: " << toc;
    return false;
  }

  if ((src[1] & kOpusPaddingFlag) == 0)
    return false;

  uint8_t padding_len = src[2];
  if (padding_len < 1 + kExtensionPayloadSize)
    return false;
  if (src.size() < padding_len)
    return false;

  size_t padding_offset = src.size() - padding_len;

  if (src[padding_offset] != ((kTimestampExtensionId << 1) | 0))
    return false;

  uint8_t payload_bytes[kExtensionPayloadSize];
  std::copy(src.begin() + padding_offset + 1,
            src.begin() + padding_offset + 1 + kExtensionPayloadSize,
            payload_bytes);

  int64_t network_timestamp;
  int32_t network_delta;

  std::span<const uint8_t> payload_span(payload_bytes);
  memcpy(&network_timestamp,
         payload_span.subspan(0, sizeof(network_timestamp)).data(),
         sizeof(network_timestamp));
  memcpy(&network_delta,
         payload_span.subspan(sizeof(network_timestamp), sizeof(network_delta))
             .data(),
         sizeof(network_delta));

  payload.timestamp = NetworkToHost64(network_timestamp);
  payload.delta_duration = NetworkToHost32(network_delta);

  return true;
}

}  // namespace

// This test verifies that a custom 64-bit timestamp can be embedded in an
// Opus packet using the extension formatting (in the padding area) and
// successfully extracted on the decoding side.
//
// It performs the following steps:
// 1. Encodes a silent audio frame to get a standard Opus packet (Code 0).
// 2. Wraps the packet into a Code 3 packet with padding containing the
//    timestamp.
// 3. Parses the modified packet to extract and verify the timestamp.
// 4. Decodes the modified packet to ensure that standard decoding still works
//    (backward compatibility), ignoring the padding.
TEST(OpusExtensionsTest, EncodeDecodeWithTimestamp) {
  WebRtcOpusEncInst* encoder;
  WebRtcOpusDecInst* decoder;

  ASSERT_EQ(0, WebRtcOpus_EncoderCreate(&encoder, 1, 0, 48000));
  absl::Cleanup cleanup_encoder = [&encoder] {
    WebRtcOpus_EncoderFree(encoder);
  };

  ASSERT_EQ(0, WebRtcOpus_DecoderCreate(&decoder, 1, 48000));
  absl::Cleanup cleanup_decoder = [&decoder] {
    WebRtcOpus_DecoderFree(decoder);
  };

  int16_t input_audio[960];
  WhiteNoiseGenerator generator(/*amplitude_dbfs=*/-30.0);
  generator.GenerateNextFrame(input_audio);
  uint8_t bitstream[2000];

  int encoded_bytes =
      WebRtcOpus_Encode(encoder, input_audio, 960, 2000, bitstream);
  ASSERT_GT(encoded_bytes, 0);

  uint8_t modified_bitstream[2000];
  size_t modified_len = 0;

  ExtensionPayload input_payload;
  input_payload.timestamp = 0x1234567890ABCDEFULL;
  input_payload.delta_duration = 0x12345678;

  std::span<const uint8_t> src_span(bitstream, encoded_bytes);
  std::span<uint8_t> dst_span(modified_bitstream, 2000);

  ASSERT_TRUE(WrapWithTimestampExtension(src_span, input_payload, dst_span,
                                         modified_len));

  ExtensionPayload output_payload = {0, 0};
  std::span<const uint8_t> modified_span(modified_bitstream, modified_len);
  ASSERT_TRUE(ParseTimestampExtension(modified_span, output_payload));
  EXPECT_EQ(input_payload.timestamp, output_payload.timestamp);
  EXPECT_EQ(input_payload.delta_duration, output_payload.delta_duration);

  RTC_LOG(LS_INFO) << "Extracted timestamp: " << output_payload.timestamp;
  RTC_LOG(LS_INFO) << "Extracted delta: " << output_payload.delta_duration;

  int16_t output_audio[960];
  int16_t audio_type;
  int decoded_samples = WebRtcOpus_Decode(
      decoder, modified_bitstream, modified_len, output_audio, &audio_type);

  EXPECT_EQ(960, decoded_samples);
}

// This test verifies that the existing WebRTC path for receiving Opus payloads
// (AudioDecoderOpusImpl::ParsePayload) safely ignores the padded content
// and works as normal.
TEST(OpusExtensionsTest, ExistingPathCompatibility) {
  const Environment env = EnvironmentFactory().Create();

  // Create a mono encoder.
  AudioEncoderOpusConfig encoder_config;
  encoder_config.frame_size_ms = 20;
  encoder_config.sample_rate_hz = 48000;
  encoder_config.num_channels = 1;
  encoder_config.bitrate_bps = 32000;
  encoder_config.application = AudioEncoderOpusConfig::ApplicationMode::kVoip;

  AudioEncoderOpusImpl encoder(env, std::move(encoder_config), 123);

  // Create a mono decoder.
  AudioDecoderOpusImpl decoder(env.field_trials(), 1, 48000);

  int16_t input_audio[480];
  WhiteNoiseGenerator generator(/*amplitude_dbfs=*/-30.0);
  generator.GenerateNextFrame(input_audio);
  Buffer payload;

  // Encode until we get a payload.
  uint32_t rtp_timestamp = 0;
  while (payload.empty()) {
    encoder.Encode(rtp_timestamp++, input_audio, &payload);
  }

  // 1. Decode the original Code 0 packet to get reference audio.
  // ParsePayload takes Buffer&& so we must make a copy.
  Buffer payload_copy(payload.data(), payload.size());
  uint32_t timestamp = 0;
  std::vector<AudioDecoder::ParseResult> parse_results_ref =
      decoder.ParsePayload(std::move(payload_copy), timestamp);
  ASSERT_EQ(parse_results_ref.size(), 1u);
  std::vector<int16_t> decoded_frame_ref(960);
  std::optional<AudioDecoder::EncodedAudioFrame::DecodeResult>
      decode_results_ref =
          parse_results_ref[0].frame->Decode(decoded_frame_ref);
  ASSERT_TRUE(decode_results_ref.has_value());

  // Reset decoder state to ensure fair comparison.
  decoder.Reset();

  // 2. Wrap payload with timestamp extension.
  uint8_t modified_bitstream[2000];
  size_t modified_len = 0;

  ExtensionPayload input_payload;
  input_payload.timestamp = 0x1234567890ABCDEFULL;
  input_payload.delta_duration = 0x12345678;

  std::span<const uint8_t> src_span(payload.data(), payload.size());
  std::span<uint8_t> dst_span(modified_bitstream, 2000);

  ASSERT_TRUE(WrapWithTimestampExtension(src_span, input_payload, dst_span,
                                         modified_len));

  // 3. Pass the modified payload to the decoder.
  Buffer modified_payload(modified_bitstream, modified_len);
  std::vector<AudioDecoder::ParseResult> parse_results =
      decoder.ParsePayload(std::move(modified_payload), timestamp);

  ASSERT_EQ(parse_results.size(), 1u);

  std::vector<int16_t> decoded_frame(960);
  std::optional<AudioDecoder::EncodedAudioFrame::DecodeResult> decode_results =
      parse_results[0].frame->Decode(decoded_frame);

  ASSERT_TRUE(decode_results.has_value());
  EXPECT_EQ(decode_results->num_decoded_samples, 960u);

  // 4. Verify that the output is bit-equal to the reference.
  EXPECT_EQ(decoded_frame_ref, decoded_frame);
}

// This test verifies that the extraction logic acts as a passive pipe
// when no extension is present in standard Opus payloads.
TEST(OpusExtensionsTest, PassivePipeForStandardPayload) {
  const Environment env = EnvironmentFactory().Create();

  // Create a mono encoder.
  AudioEncoderOpusConfig encoder_config;
  encoder_config.frame_size_ms = 20;
  encoder_config.sample_rate_hz = 48000;
  encoder_config.num_channels = 1;
  encoder_config.bitrate_bps = 32000;
  encoder_config.application = AudioEncoderOpusConfig::ApplicationMode::kVoip;

  AudioEncoderOpusImpl encoder(env, std::move(encoder_config), 123);

  int16_t input_audio[480];
  WhiteNoiseGenerator generator(/*amplitude_dbfs=*/-30.0);
  generator.GenerateNextFrame(input_audio);
  Buffer payload;

  // Encode until we get a payload.
  uint32_t rtp_timestamp = 0;
  while (payload.empty()) {
    encoder.Encode(rtp_timestamp++, input_audio, &payload);
  }

  ASSERT_GT(payload.size(), 0u);

  // Pass the raw payload (without modification) to ParseTimestampExtension.
  ExtensionPayload output_payload = {0, 0};
  std::span<const uint8_t> src_span(payload.data(), payload.size());

  // It should return false because standard payloads do not have the extension.
  EXPECT_FALSE(ParseTimestampExtension(src_span, output_payload));
}

}  // namespace webrtc
