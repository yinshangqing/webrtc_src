/*
 *  Copyright 2026 The WebRTC Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#ifndef P2P_BASE_QUIC_TRANSPORT_INTERNAL_H_
#define P2P_BASE_QUIC_TRANSPORT_INTERNAL_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "absl/strings/string_view.h"
#include "api/rtc_error.h"
#include "api/scoped_refptr.h"
#include "api/units/timestamp.h"
#include "p2p/base/ice_transport_internal.h"
#include "p2p/base/packet_transport_internal.h"
#include "rtc_base/callback_list.h"
#include "rtc_base/rtc_certificate.h"
#include "rtc_base/ssl_certificate.h"

namespace webrtc {

enum class QuicTransportState {
  kNew,
  kConnecting,
  kConnected,
  kClosed,
  kFailed,
};

// QuicTransportInternal is an internal interface that handles QUIC connection
// establishment and multiplexing of streams and datagrams.
class QuicTransportInternal : public PacketTransportInternal {
 public:
  ~QuicTransportInternal() override;

  QuicTransportInternal(const QuicTransportInternal&) = delete;
  QuicTransportInternal& operator=(const QuicTransportInternal&) = delete;

  virtual QuicTransportState quic_state() const = 0;

  virtual bool SetLocalCertificate(
      const scoped_refptr<RTCCertificate>& certificate) = 0;

  // Set QUIC remote fingerprint and role. Must be after local identity set.
  virtual RTCError SetRemoteParameters(absl::string_view digest_alg,
                                       const uint8_t* digest,
                                       size_t digest_len,
                                       std::optional<SSLRole> role) = 0;

  // Expose the underlying IceTransport.
  virtual IceTransportInternal* ice_transport() = 0;

  // Datagram API
  virtual RTCError SendDatagram(std::span<const uint8_t> data) = 0;

  // Stream API
  // Creates a new outgoing stream.
  virtual int CreateStream() = 0;
  // Sends data on a specific stream.
  virtual RTCError SendStreamData(int stream_id,
                                  std::span<const uint8_t> data,
                                  bool fin) = 0;

  // F: void(QuicTransportInternal*, QuicTransportState)
  void SubscribeQuicTransportState(
      void* tag,
      absl::AnyInvocable<void(QuicTransportInternal*, QuicTransportState)>
          callback) {
    quic_transport_state_callback_list_.AddReceiver(tag, std::move(callback));
  }
  void UnsubscribeQuicTransportState(void* tag) {
    quic_transport_state_callback_list_.RemoveReceivers(tag);
  }

  // F: void(std::span<const uint8_t>)
  void SubscribeDatagramReceived(
      void* tag,
      absl::AnyInvocable<void(std::span<const uint8_t>)> callback) {
    datagram_received_callback_list_.AddReceiver(tag, std::move(callback));
  }
  void UnsubscribeDatagramReceived(void* tag) {
    datagram_received_callback_list_.RemoveReceivers(tag);
  }

 protected:
  QuicTransportInternal();

  void NotifyQuicTransportState(QuicTransportState state);
  void NotifyDatagramReceived(std::span<const uint8_t> data);

 private:
  CallbackList<QuicTransportInternal*, QuicTransportState>
      quic_transport_state_callback_list_;
  CallbackList<std::span<const uint8_t>> datagram_received_callback_list_;
};

}  // namespace webrtc

#endif  // P2P_BASE_QUIC_TRANSPORT_INTERNAL_H_
