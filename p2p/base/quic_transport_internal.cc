/*
 *  Copyright 2026 The WebRTC Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "p2p/base/quic_transport_internal.h"

#include <utility>

namespace webrtc {

QuicTransportInternal::QuicTransportInternal() = default;

QuicTransportInternal::~QuicTransportInternal() = default;

void QuicTransportInternal::NotifyQuicTransportState(QuicTransportState state) {
  quic_transport_state_callback_list_.Send(this, state);
}

void QuicTransportInternal::NotifyDatagramReceived(
    std::span<const uint8_t> data) {
  datagram_received_callback_list_.Send(data);
}

}  // namespace webrtc
