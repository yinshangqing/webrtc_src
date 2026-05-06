/*
 *  Copyright 2015 The WebRTC Project Authors. All rights reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#ifndef RTC_BASE_RATE_TRACKER_H_
#define RTC_BASE_RATE_TRACKER_H_

#include <stdint.h>
#include <stdlib.h>

#include "api/units/time_delta.h"
#include "api/units/timestamp.h"

#ifdef RTC_USE_RUST
#include "rtc_base/rate_tracker_ffi.rs.h"  // nogncheck
#endif

namespace webrtc {

namespace rate_tracker_internal {

class RateTracker {
 public:
  RateTracker(int64_t bucket_milliseconds, size_t bucket_count);
  ~RateTracker();

  double ComputeRateForInterval(Timestamp current_time,
                                TimeDelta interval) const;

  double Rate(Timestamp current_time) const;

  int64_t TotalSampleCount() const;

  void Update(int64_t sample_count, Timestamp now);

 private:
  void EnsureInitialized(int64_t current_time_ms);
  size_t NextBucketIndex(size_t bucket_index) const;

  const int64_t bucket_milliseconds_;
  const size_t bucket_count_;
  int64_t* sample_buckets_;
  size_t total_sample_count_;
  size_t current_bucket_;
  int64_t bucket_start_time_milliseconds_;
  int64_t initialization_time_milliseconds_;
};

}  // namespace rate_tracker_internal

// Computes units per second over a given interval by tracking the units over
// each bucket of a given size and calculating the instantaneous rate assuming
// that over each bucket the rate was constant.
class RateTracker {
 public:
  RateTracker(int64_t bucket_milliseconds, size_t bucket_count);
  ~RateTracker();

  double ComputeRateForInterval(Timestamp current_time,
                                TimeDelta interval) const;

  double Rate(Timestamp current_time) const;

  int64_t TotalSampleCount() const;

  void Update(int64_t sample_count, Timestamp now);

 private:
#ifdef RTC_USE_RUST
  rust::Box<RustRateTracker> rust_tracker_;
#else
  rate_tracker_internal::RateTracker cpp_tracker_;
#endif
};

}  //  namespace webrtc

#endif  // RTC_BASE_RATE_TRACKER_H_
