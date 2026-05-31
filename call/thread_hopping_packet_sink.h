/*
 *  Copyright (c) 2026 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#ifndef CALL_THREAD_HOPPING_PACKET_SINK_H_
#define CALL_THREAD_HOPPING_PACKET_SINK_H_

#include <utility>

#include "api/task_queue/pending_task_safety_flag.h"
#include "api/task_queue/task_queue_base.h"
#include "call/rtp_packet_sink_interface.h"
#include "modules/rtp_rtcp/source/rtp_packet_received.h"

namespace webrtc {

// Helper class that wraps a delegate `RtpPacketSinkInterface` and safely
// marshals packet delivery from the network thread to the worker thread.
//
// `OnRtpPacket` is always called on the network thread. When the network and
// worker threads are separate, this class asynchronously posts a task to the
// worker thread for delivery. When they are the same thread (such as in
// single-threaded configurations or unit tests), it executes synchronously
// directly on the current thread to avoid unnecessary posting latency.
class ThreadHoppingPacketSink : public RtpPacketSinkInterface {
 public:
  ThreadHoppingPacketSink(TaskQueueBase* worker_thread,
                          RtpPacketSinkInterface* delegate_sink,
                          scoped_refptr<PendingTaskSafetyFlag> task_safety)
      : worker_thread_(worker_thread),
        delegate_sink_(delegate_sink),
        task_safety_(std::move(task_safety)) {}

  void OnRtpPacket(const RtpPacketReceived& packet) override {
    // When the worker thread and network thread are the same object (e.g., in
    // single-threaded configurations, or in unit tests where a single-threaded
    // RunLoop is used as both), we can deliver synchronously since we are
    // already running on the correct thread context and the delegate is
    // guaranteed to be alive.
    if (worker_thread_->IsCurrent()) {
      delegate_sink_->OnRtpPacket(packet);
    } else {
      worker_thread_->PostTask(SafeTask(
          task_safety_,
          [sink = delegate_sink_, packet]() { sink->OnRtpPacket(packet); }));
    }
  }

 private:
  TaskQueueBase* const worker_thread_;
  RtpPacketSinkInterface* const delegate_sink_;
  const scoped_refptr<PendingTaskSafetyFlag> task_safety_;
};

}  // namespace webrtc

#endif  // CALL_THREAD_HOPPING_PACKET_SINK_H_
