/*
 *  Copyright 2026 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include "modules/sframe/sframe_decrypt_error_reporter.h"

#include <memory>
#include <optional>
#include <utility>

#include "api/frame_transformer_interface.h"
#include "api/make_ref_counted.h"
#include "api/scoped_refptr.h"
#include "api/sframe/sframe_decryptor_interface.h"

namespace webrtc {

scoped_refptr<SframeDecryptErrorReporter> SframeDecryptErrorReporter::Create(
    SframeDecryptErrorCallback error_callback) {
  return make_ref_counted<SframeDecryptErrorReporter>(
      std::move(error_callback));
}

SframeDecryptErrorReporter::SframeDecryptErrorReporter(
    SframeDecryptErrorCallback error_callback)
    : error_callback_(std::move(error_callback)) {}

void SframeDecryptErrorReporter::ReportError(
    SframeDecryptErrorType error_type,
    std::unique_ptr<TransformableFrameInterface> frame) {
  // Suppress consecutive duplicates of the same failure type.
  if (last_reported_error_type_ == error_type) {
    return;
  }
  last_reported_error_type_ = error_type;

  if (!error_callback_) {
    return;
  }

  SframeDecryptError error;
  error.error_type = error_type;
  // TODO(bugs.webrtc.org/479862368): populate `key_id` once the Sframe library
  // returns the parsed key id for kKeyId failures.
  error.frame = std::move(frame);
  error_callback_(std::move(error));
}

void SframeDecryptErrorReporter::ReportSuccess() {
  last_reported_error_type_ = std::nullopt;
}

}  // namespace webrtc
