/*
 *  Copyright (c) 2018 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */
#ifndef CALL_PACKET_RECEIVER_H_
#define CALL_PACKET_RECEIVER_H_

#include <cstdint>
#include <optional>
#include <type_traits>
#include <utility>

#include "absl/functional/any_invocable.h"
#include "api/media_types.h"
#include "modules/rtp_rtcp/source/rtp_packet_received.h"
#include "rtc_base/copy_on_write_buffer.h"

namespace webrtc {

class PacketReceiver {
 public:
  // Demux RTCP packets. Must be called on the worker thread.
  virtual void DeliverRtcpPacket(CopyOnWriteBuffer packet) = 0;

  struct UndemuxablePacketResult {
    bool should_retry = false;
    std::optional<uint32_t> ssrc;
    std::optional<uint32_t> rtx_ssrc;
  };

  // Wrapper class to preserve backward compatibility with legacy downstream
  // implementations that pass handlers returning bool instead of
  // UndemuxablePacketResult.
  class OnUndemuxablePacketHandler {
   public:
    // Constructor accepting any callable returning UndemuxablePacketResult
    template <typename F,
              typename std::enable_if_t<
                  std::is_invocable_r_v<UndemuxablePacketResult,
                                        F,
                                        const RtpPacketReceived&>>* = nullptr>
    OnUndemuxablePacketHandler(F&& handler)  // NOLINT(runtime/explicit)
        : handler_(std::forward<F>(handler)) {}

    // Deprecated constructor accepting any legacy callable returning bool
    template <typename F,
              typename std::enable_if_t<
                  std::is_invocable_r_v<bool, F, const RtpPacketReceived&> &&
                  !std::is_invocable_r_v<UndemuxablePacketResult,
                                         F,
                                         const RtpPacketReceived&>>* = nullptr>
    [[deprecated("Use lambdas returning UndemuxablePacketResult instead.")]]
    OnUndemuxablePacketHandler(
        F&& legacy_handler) {  // NOLINT(runtime/explicit)
      handler_ = [legacy_handler = std::forward<F>(legacy_handler)](
                     const RtpPacketReceived& packet) mutable {
        return UndemuxablePacketResult{.should_retry = legacy_handler(packet)};
      };
    }

    OnUndemuxablePacketHandler(OnUndemuxablePacketHandler&&) = default;
    OnUndemuxablePacketHandler& operator=(OnUndemuxablePacketHandler&&) =
        default;
    OnUndemuxablePacketHandler(const OnUndemuxablePacketHandler&) = delete;
    OnUndemuxablePacketHandler& operator=(const OnUndemuxablePacketHandler&) =
        delete;

    UndemuxablePacketResult operator()(const RtpPacketReceived& packet) {
      return handler_(packet);
    }

   private:
    absl::AnyInvocable<UndemuxablePacketResult(
        const RtpPacketReceived& parsed_packet)>
        handler_;
  };

  // Called on the network thread.
  // If `media_type` is not Audio or Video, packets may be used for BWE
  // calculations but are not demuxed.
  virtual void DeliverRtpPacket(
      MediaType media_type,
      RtpPacketReceived packet,
      OnUndemuxablePacketHandler undemuxable_packet_handler) = 0;

 protected:
  virtual ~PacketReceiver() {}
};

}  // namespace webrtc

#endif  // CALL_PACKET_RECEIVER_H_
