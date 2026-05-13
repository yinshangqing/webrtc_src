/*
 *  Copyright (c) 2017 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "call/rtp_stream_receiver_controller.h"

#include <cstdint>
#include <memory>
#include <utility>

#include "api/scoped_refptr.h"
#include "api/sequence_checker.h"
#include "api/task_queue/pending_task_safety_flag.h"
#include "api/task_queue/task_queue_base.h"
#include "call/rtp_packet_sink_interface.h"
#include "call/rtp_stream_receiver_controller_interface.h"
#include "rtc_base/checks.h"
#include "rtc_base/logging.h"

namespace webrtc {

RtpStreamReceiverController::Receiver::Receiver(
    RtpStreamReceiverController* controller,
    uint32_t ssrc,
    RtpPacketSinkInterface* sink)
    : controller_(controller), sink_(sink) {
  controller_->sink_validator_->OnSinkAdded(sink_);
  if (controller_->network_thread_->IsCurrent()) {
    const bool sink_added = controller_->AddSink(ssrc, sink_);
    if (!sink_added) {
      RTC_LOG(LS_ERROR)
          << "RtpStreamReceiverController::Receiver::Receiver: Sink "
             "could not be added for SSRC="
          << ssrc << ".";
    }
  } else {
    controller_->network_thread_->PostTask(SafeTask(
        controller_->network_safety_,
        [controller = controller_, ssrc, sink = sink_] {
          const bool sink_added = controller->AddSink(ssrc, sink);
          if (!sink_added) {
            RTC_LOG(LS_ERROR)
                << "RtpStreamReceiverController::Receiver::Receiver: Sink "
                   "could not be added for SSRC="
                << ssrc << ".";
          }
        }));
  }
}

RtpStreamReceiverController::Receiver::~Receiver() {
  controller_->sink_validator_->OnSinkRemoved(sink_);
  if (controller_->network_thread_->IsCurrent()) {
    controller_->RemoveSink(sink_);
  } else {
    controller_->network_thread_->PostTask(SafeTask(
        controller_->network_safety_, [controller = controller_, sink = sink_] {
          controller->RemoveSink(sink);
        }));
  }
}

RtpStreamReceiverController::RtpStreamReceiverController(
    TaskQueueBase* network_thread,
    scoped_refptr<PendingTaskSafetyFlag> network_safety,
    TaskQueueBase* worker_thread,
    scoped_refptr<PendingTaskSafetyFlag> worker_safety,
    RtpSinkValidator* sink_validator)
    : network_thread_(network_thread),
      network_safety_(network_safety),
      worker_thread_(worker_thread),
      worker_safety_(worker_safety),
      sink_validator_(sink_validator) {
  RTC_DCHECK(network_thread_);
  RTC_DCHECK(network_safety_);
  RTC_DCHECK(worker_thread_);
  RTC_DCHECK(worker_safety_);
  RTC_DCHECK(sink_validator_);
  demuxer_sequence_.Detach();
}

RtpStreamReceiverController::~RtpStreamReceiverController() = default;

std::unique_ptr<RtpStreamReceiverInterface>
RtpStreamReceiverController::CreateReceiver(uint32_t ssrc,
                                            RtpPacketSinkInterface* sink) {
  return std::make_unique<Receiver>(this, ssrc, sink);
}

void RtpStreamReceiverController::DisconnectFromNetworkThread() {
  RTC_DCHECK_RUN_ON(&demuxer_sequence_);
  demuxer_.RemoveAllSinks();
}

bool RtpStreamReceiverController::IsEmpty() const {
  RTC_DCHECK_RUN_ON(&demuxer_sequence_);
  return demuxer_.IsEmpty();
}

RtpPacketSinkInterface* RtpStreamReceiverController::ResolveSink(
    const RtpPacketReceived& packet) {
  RTC_DCHECK_RUN_ON(&demuxer_sequence_);
  return demuxer_.ResolveSink(packet);
}

bool RtpStreamReceiverController::OnRtpPacket(const RtpPacketReceived& packet) {
  RTC_DCHECK_RUN_ON(&demuxer_sequence_);
  return demuxer_.OnRtpPacket(packet);
}

void RtpStreamReceiverController::OnRecoveredPacket(
    const RtpPacketReceived& packet) {
  if (network_thread_->IsCurrent()) {
    RTC_DCHECK_RUN_ON(&demuxer_sequence_);
    RtpPacketSinkInterface* sink = demuxer_.ResolveSink(packet);
    if (sink) {
      worker_thread_->PostTask(
          SafeTask(worker_safety_,
                   [sink, validator = sink_validator_, packet]() mutable {
                     if (validator->IsValidSink(sink)) {
                       sink->OnRtpPacket(packet);
                     }
                   }));
    }
  } else {
    network_thread_->PostTask(
        SafeTask(network_safety_, [this, packet]() mutable {
          RTC_DCHECK_RUN_ON(&demuxer_sequence_);
          RtpPacketSinkInterface* sink = demuxer_.ResolveSink(packet);
          if (sink) {
            worker_thread_->PostTask(SafeTask(
                worker_safety_, [sink, validator = sink_validator_,
                                 packet = std::move(packet)]() mutable {
                  if (validator->IsValidSink(sink)) {
                    sink->OnRtpPacket(packet);
                  }
                }));
          }
        }));
  }
}

bool RtpStreamReceiverController::AddSink(uint32_t ssrc,
                                          RtpPacketSinkInterface* sink) {
  RTC_DCHECK_RUN_ON(&demuxer_sequence_);
  return demuxer_.AddSink(ssrc, sink);
}

bool RtpStreamReceiverController::RemoveSink(
    const RtpPacketSinkInterface* sink) {
  RTC_DCHECK_RUN_ON(&demuxer_sequence_);
  return demuxer_.RemoveSink(sink);
}

}  // namespace webrtc
