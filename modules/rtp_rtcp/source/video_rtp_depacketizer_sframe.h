/*
 *  Copyright 2026 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#ifndef MODULES_RTP_RTCP_SOURCE_VIDEO_RTP_DEPACKETIZER_SFRAME_H_
#define MODULES_RTP_RTCP_SOURCE_VIDEO_RTP_DEPACKETIZER_SFRAME_H_

#include <memory>

#include "modules/rtp_rtcp/source/sframe_rtp_packet_received.h"

namespace webrtc {

class RtpPacketReceived;

// Stateless parser for the SFrame RTP payload descriptor. Consumes the first
// byte of the payload, returns a SframeRtpPacketReceived carrying the parsed
// SFrameDescriptor and a copy of the packet whose payload has had the
// descriptor byte stripped.
class VideoRtpDepacketizerSframe {
 public:
  static std::unique_ptr<SframeRtpPacketReceived> Parse(
      const RtpPacketReceived& packet);
};

}  // namespace webrtc

#endif  // MODULES_RTP_RTCP_SOURCE_VIDEO_RTP_DEPACKETIZER_SFRAME_H_
