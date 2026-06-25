/*
 *  Copyright 2026 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#ifndef MODULES_SFRAME_SFRAME_DECRYPT_ERROR_REPORTER_H_
#define MODULES_SFRAME_SFRAME_DECRYPT_ERROR_REPORTER_H_

#include <memory>
#include <optional>

#include "api/frame_transformer_interface.h"
#include "api/ref_count.h"
#include "api/scoped_refptr.h"
#include "api/sframe/sframe_decryptor_interface.h"

namespace webrtc {

// Wraps the application-supplied `SframeDecryptErrorCallback` and owns failure
// reporting for a single receive stream. It assembles the `SframeDecryptError`
// event, deduplicates consecutive identical failures so a sustained failure
// (e.g. a missing key for a whole call) raises a single event rather than one
// per frame/packet, and invokes the callback.
class SframeDecryptErrorReporter : public RefCountInterface {
 public:
  static scoped_refptr<SframeDecryptErrorReporter> Create(
      SframeDecryptErrorCallback error_callback);

  explicit SframeDecryptErrorReporter(
      SframeDecryptErrorCallback error_callback);

  // Reports a decryption failure of `error_type` for the offending `frame`
  // (frame/packet context). Consecutive failures of the same type are reported
  // only once until `ReportSuccess()` is called.
  void ReportError(SframeDecryptErrorType error_type,
                   std::unique_ptr<TransformableFrameInterface> frame);

  // Notes a successful decryption, clearing the dedup latch so a later failure
  // of the same type is reported again.
  void ReportSuccess();

 private:
  SframeDecryptErrorCallback error_callback_;

  // Last reported error type; nullopt before any failure or after a success.
  std::optional<SframeDecryptErrorType> last_reported_error_type_;
};

}  // namespace webrtc

#endif  // MODULES_SFRAME_SFRAME_DECRYPT_ERROR_REPORTER_H_
