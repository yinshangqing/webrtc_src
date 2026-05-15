/*
 *  Copyright (c) 2024 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "modules/rtp_rtcp/source/frame_object.h"

#include <memory>
#include <optional>

#include "api/rtp_packet_infos.h"
#include "api/transport/rtp/dependency_descriptor.h"
#include "api/video/encoded_image.h"
#include "api/video/video_codec_type.h"
#include "api/video/video_content_type.h"
#include "api/video/video_rotation.h"
#include "api/video/video_timing.h"
#include "modules/rtp_rtcp/source/rtp_video_header.h"
#include "test/gtest.h"

namespace webrtc {
namespace {

std::unique_ptr<RtpFrameObject> MakeFrame(const RTPVideoHeader& header) {
  return std::make_unique<RtpFrameObject>(
      /*first_seq_num=*/0, /*last_seq_num=*/0, /*markerBit=*/true,
      /*times_nacked=*/0,
      /*first_packet_received_time=*/std::nullopt,
      /*last_packet_received_time=*/std::nullopt,
      /*rtp_timestamp=*/0, /*ntp_time_ms=*/0, VideoSendTiming(),
      /*payload_type=*/0, kVideoCodecGeneric, kVideoRotation_0,
      VideoContentType::UNSPECIFIED, header,
      /*color_space=*/std::nullopt,
      /*frame_instrumentation_data=*/std::nullopt, RtpPacketInfos(),
      EncodedImageBuffer::Create(0));
}

RTPVideoHeader MakeHeaderWithDd(
    std::initializer_list<DecodeTargetIndication> dtis,
    std::initializer_list<int> chain_diffs) {
  RTPVideoHeader header;
  auto& generic = header.generic.emplace();
  for (DecodeTargetIndication dti : dtis)
    generic.decode_target_indications.push_back(dti);
  for (int diff : chain_diffs)
    generic.chain_diffs.push_back(diff);
  return header;
}

using DTI = DecodeTargetIndication;

TEST(RtpFrameObjectTest, NoDependencyDescriptorNotRecoveryPoint) {
  EXPECT_FALSE(MakeFrame(RTPVideoHeader())->is_dd_recovery_point);
}

TEST(RtpFrameObjectTest, AllSwitchZeroChainDiffsIsRecoveryPoint) {
  EXPECT_TRUE(MakeFrame(MakeHeaderWithDd({DTI::kSwitch, DTI::kSwitch}, {0, 0}))
                  ->is_dd_recovery_point);
}

TEST(RtpFrameObjectTest, AllNotPresentZeroChainDiffsIsRecoveryPoint) {
  EXPECT_TRUE(
      MakeFrame(MakeHeaderWithDd({DTI::kNotPresent, DTI::kNotPresent}, {0, 0}))
          ->is_dd_recovery_point);
}

TEST(RtpFrameObjectTest, MixedSwitchNotPresentZeroChainDiffsIsRecoveryPoint) {
  EXPECT_TRUE(
      MakeFrame(MakeHeaderWithDd({DTI::kSwitch, DTI::kNotPresent}, {0, 0}))
          ->is_dd_recovery_point);
}

TEST(RtpFrameObjectTest, RequiredDtiNotRecoveryPoint) {
  EXPECT_FALSE(
      MakeFrame(MakeHeaderWithDd({DTI::kSwitch, DTI::kRequired}, {0, 0}))
          ->is_dd_recovery_point);
}

TEST(RtpFrameObjectTest, DiscardableDtiNotRecoveryPoint) {
  EXPECT_FALSE(
      MakeFrame(MakeHeaderWithDd({DTI::kSwitch, DTI::kDiscardable}, {0, 0}))
          ->is_dd_recovery_point);
}

TEST(RtpFrameObjectTest, NonZeroChainDiffNotRecoveryPoint) {
  EXPECT_FALSE(MakeFrame(MakeHeaderWithDd({DTI::kSwitch, DTI::kSwitch}, {0, 1}))
                   ->is_dd_recovery_point);
}

TEST(RtpFrameObjectTest, AllNonZeroChainDiffsNotRecoveryPoint) {
  EXPECT_FALSE(MakeFrame(MakeHeaderWithDd({DTI::kSwitch, DTI::kSwitch}, {1, 1}))
                   ->is_dd_recovery_point);
}

TEST(RtpFrameObjectTest, EmptyChainDiffsNotRecoveryPoint) {
  EXPECT_FALSE(MakeFrame(MakeHeaderWithDd({DTI::kSwitch, DTI::kSwitch}, {}))
                   ->is_dd_recovery_point);
}

TEST(RtpFrameObjectTest, EmptyDtisNotRecoveryPoint) {
  EXPECT_FALSE(MakeFrame(MakeHeaderWithDd({}, {0, 0}))->is_dd_recovery_point);
}

}  // namespace
}  // namespace webrtc
