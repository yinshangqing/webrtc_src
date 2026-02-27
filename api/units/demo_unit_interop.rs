// Copyright (c) 2026 The WebRTC project authors. All Rights Reserved.
//
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file in the root of the source
// tree. An additional intellectual property rights grant can be found
// in the file PATENTS.  All contributing project authors may
// be found in the AUTHORS file in the root of the source tree.

use units_rs::TimeDelta;
use units_rs::Timestamp;

#[cxx::bridge(namespace = "webrtc")]
mod ffi {
    unsafe extern "C++" {
        include!("api/units/timestamp.h");
        type Timestamp = units_rs::Timestamp;
        include!("api/units/time_delta.h");
        type TimeDelta = units_rs::TimeDelta;
    }
    extern "Rust" {
        fn add_timestamp_with_time_delta(ts: Timestamp, td: TimeDelta) -> Timestamp;
        fn half_time_delta(td: TimeDelta) -> TimeDelta;
    }
}

pub fn add_timestamp_with_time_delta(ts: Timestamp, td: TimeDelta) -> Timestamp {
    ts + td
}

pub fn half_time_delta(td: TimeDelta) -> TimeDelta {
    td / 2
}
