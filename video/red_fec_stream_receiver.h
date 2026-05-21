/*
 *  Copyright (c) 2026 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#ifndef VIDEO_RED_FEC_STREAM_RECEIVER_H_
#define VIDEO_RED_FEC_STREAM_RECEIVER_H_

#include <memory>

#include "api/sequence_checker.h"
#include "call/rtp_packet_sink_interface.h"
#include "modules/rtp_rtcp/include/recovered_packet_receiver.h"
#include "modules/rtp_rtcp/source/ulpfec_receiver.h"
#include "rtc_base/system/no_unique_address.h"
#include "rtc_base/thread_annotations.h"
#include "system_wrappers/include/clock.h"

namespace webrtc {

class RedFecStreamReceiver : public RtpPacketSinkInterface,
                             public RecoveredPacketReceiver {
 public:
  RedFecStreamReceiver(uint32_t ssrc,
                       int red_payload_type,
                       int ulpfec_payload_type,
                       RtpPacketSinkInterface* delegate_sink,
                       Clock* clock);
  ~RedFecStreamReceiver() override;

  // Implements RtpPacketSinkInterface.
  void OnRtpPacket(const RtpPacketReceived& packet) override;

  // Implements RecoveredPacketReceiver.
  void OnRecoveredPacket(const RtpPacketReceived& packet) override;

  void SetProtectionPayloadTypes(int red_payload_type, int ulpfec_payload_type);

 private:
  const uint32_t ssrc_;
  int red_payload_type_;
  int ulpfec_payload_type_;
  RtpPacketSinkInterface* const delegate_sink_;
  Clock* const clock_;

  std::unique_ptr<UlpfecReceiver> ulpfec_receiver_;
};

}  // namespace webrtc

#endif  // VIDEO_RED_FEC_STREAM_RECEIVER_H_
