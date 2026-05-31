/*
 *  Copyright (c) 2026 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "video/red_fec_stream_receiver.h"

#include <cstdint>
#include <memory>

#include "call/rtp_packet_sink_interface.h"
#include "modules/rtp_rtcp/source/rtp_packet_received.h"
#include "modules/rtp_rtcp/source/ulpfec_receiver.h"
#include "rtc_base/logging.h"
#include "system_wrappers/include/clock.h"

namespace webrtc {

RedFecStreamReceiver::RedFecStreamReceiver(
    uint32_t ssrc,
    int red_payload_type,
    int ulpfec_payload_type,
    RtpPacketSinkInterface* delegate_sink,
    Clock* clock)
    : ssrc_(ssrc),
      red_payload_type_(red_payload_type),
      ulpfec_payload_type_(ulpfec_payload_type),
      delegate_sink_(delegate_sink),
      clock_(clock) {
  if (red_payload_type_ >= 0 && ulpfec_payload_type_ >= 0) {
    ulpfec_receiver_ = std::make_unique<UlpfecReceiver>(
        ssrc_, ulpfec_payload_type_, this, clock_);
  }
}

void RedFecStreamReceiver::SetProtectionPayloadTypes(int red_payload_type,
                                                     int ulpfec_payload_type) {
  red_payload_type_ = red_payload_type;
  ulpfec_payload_type_ = ulpfec_payload_type;
  if (red_payload_type_ >= 0 && ulpfec_payload_type_ >= 0) {
    ulpfec_receiver_ = std::make_unique<UlpfecReceiver>(
        ssrc_, ulpfec_payload_type_, this, clock_);
  } else {
    ulpfec_receiver_.reset();
  }
}

RedFecStreamReceiver::~RedFecStreamReceiver() {}

void RedFecStreamReceiver::OnRtpPacket(const RtpPacketReceived& packet) {
  if (packet.payload_size() == 0) {
    delegate_sink_->OnRtpPacket(packet);
    return;
  }

  if (packet.PayloadType() == red_payload_type_) {
    if (ulpfec_receiver_) {
      uint8_t payload_type = packet.payload()[0] & 0x7f;
      if (payload_type == ulpfec_payload_type_) {
        // Notify the delegate sink about the received FEC packet by sending
        // an empty packet with the same header. This prevents the receiver
        // from treating this sequence number as a missing media packet and
        // issuing NACKs.
        RtpPacketReceived empty_packet;
        empty_packet.CopyHeaderFrom(packet);
        empty_packet.set_arrival_time(packet.arrival_time());
        empty_packet.set_recovered(packet.recovered());
        empty_packet.set_ecn(packet.ecn());
        empty_packet.set_payload_type_frequency(
            packet.payload_type_frequency());
        delegate_sink_->OnRtpPacket(empty_packet);
      }
      if (ulpfec_receiver_->AddReceivedRedPacket(packet)) {
        ulpfec_receiver_->ProcessReceivedFec();
      }
    }
    return;
  }

  delegate_sink_->OnRtpPacket(packet);
}

void RedFecStreamReceiver::OnRecoveredPacket(const RtpPacketReceived& packet) {
  if (packet.PayloadType() == red_payload_type_) {
    RTC_LOG(LS_WARNING) << "Discarding recovered packet with RED encapsulation";
    return;
  }
  delegate_sink_->OnRtpPacket(packet);
}

}  // namespace webrtc
