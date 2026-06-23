/*
 *  Copyright (c) 2025 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "api/audio_codecs/builtin_audio_decoder_factory.h"
#include "api/audio_codecs/builtin_audio_encoder_factory.h"
#include "api/make_ref_counted.h"
#include "api/peer_connection_interface.h"
#include "api/scoped_refptr.h"
#include "api/test/rtc_error_matchers.h"
#include "modules/audio_coding/codecs/opus/end_to_end_latency_manager.h"
#include "modules/audio_coding/codecs/opus/latency_aware_audio_decoder_factory.h"
#include "modules/audio_coding/codecs/opus/latency_aware_audio_encoder_factory.h"
#include "pc/test/integration_test_helpers.h"
#include "rtc_base/logging.h"
#include "rtc_base/synchronization/mutex.h"
#include "system_wrappers/include/clock.h"
#include "test/gmock.h"
#include "test/gtest.h"
#include "test/wait_until.h"

namespace webrtc {

namespace {}

class LatencyAwareIntegrationTest : public PeerConnectionIntegrationBaseTest {
 public:
  LatencyAwareIntegrationTest()
      : PeerConnectionIntegrationBaseTest(SdpSemantics::kUnifiedPlan) {}

  void SetUp() override {
    caller_latency_manager_ =
        make_ref_counted<EndToEndLatencyManager>(Clock::GetRealTimeClock());
    latency_manager_ =
        make_ref_counted<EndToEndLatencyManager>(Clock::GetRealTimeClock());
  }

  bool SetupLatencyAwarePeerConnections() {
    PeerConnectionInterface::RTCConfiguration caller_config;
    caller_config.sdp_semantics = SdpSemantics::kUnifiedPlan;
    PeerConnectionInterface::RTCConfiguration callee_config;
    callee_config.sdp_semantics = SdpSemantics::kUnifiedPlan;

    // Create custom factories for the caller.
    auto audio_encoder_factory =
        make_ref_counted<LatencyAwareAudioEncoderFactory>(
            CreateBuiltinAudioEncoderFactory(), caller_latency_manager_);
    auto audio_decoder_factory =
        make_ref_counted<LatencyAwareAudioDecoderFactory>(
            CreateBuiltinAudioDecoderFactory(), caller_latency_manager_);

    SetCallerPcWrapperAndReturnCurrent(CreatePeerConnectionWrapper(
        kCallerName, nullptr, &caller_config,
        PeerConnectionDependencies(nullptr), nullptr,
        /*reset_encoder_factory=*/false,
        /*reset_decoder_factory=*/false,
        /*create_media_engine=*/true, std::move(audio_encoder_factory),
        std::move(audio_decoder_factory)));

    // Create custom factories for the callee.
    auto callee_audio_encoder_factory =
        make_ref_counted<LatencyAwareAudioEncoderFactory>(
            CreateBuiltinAudioEncoderFactory(), latency_manager_);
    auto callee_audio_decoder_factory =
        make_ref_counted<LatencyAwareAudioDecoderFactory>(
            CreateBuiltinAudioDecoderFactory(), latency_manager_);

    SetCalleePcWrapperAndReturnCurrent(CreatePeerConnectionWrapper(
        kCalleeName, nullptr, &callee_config,
        PeerConnectionDependencies(nullptr), nullptr,
        /*reset_encoder_factory=*/false,
        /*reset_decoder_factory=*/false,
        /*create_media_engine=*/true, std::move(callee_audio_encoder_factory),
        std::move(callee_audio_decoder_factory)));

    return caller() && callee();
  }

  scoped_refptr<EndToEndLatencyManager> caller_latency_manager_;
  scoped_refptr<EndToEndLatencyManager> latency_manager_;
};

TEST_F(LatencyAwareIntegrationTest, LatencyIsMeasured) {
  ASSERT_TRUE(SetupLatencyAwarePeerConnections());
  ConnectFakeSignaling();

  caller()->AddAudioTrack();
  callee()->AddAudioTrack();

  caller()->CreateAndSetAndSignalOffer();
  ASSERT_THAT(WaitUntil([&] { return SignalingStateStable(); },
                        ::testing::IsTrue(), {.timeout = kDefaultTimeout}),
              IsRtcOk());

  // Wait for media to flow and latency to be measured.
  // The managers should exchange Ping/Pong and eventually calculate RTT.
  EXPECT_THAT(
      WaitUntil(
          [&] { return caller_latency_manager_->GetLastRttMs().has_value(); },
          ::testing::IsTrue(), {.timeout = kMaxWaitForFrames}),
      IsRtcOk());

  if (caller_latency_manager_->GetLastRttMs().has_value()) {
    RTC_LOG(LS_INFO) << "Measured RTT: "
                     << *caller_latency_manager_->GetLastRttMs() << " ms";
    EXPECT_GT(*caller_latency_manager_->GetLastRttMs(), 0);
  }
}

TEST_F(LatencyAwareIntegrationTest, LatencyIsMeasuredSampled) {
  std::vector<int64_t> caller_rtts;
  std::vector<int64_t> callee_rtts;
  // TODO(tommi): Don't use a mutex.
  Mutex mutex;

  caller_latency_manager_->SetPingInterval(100);
  caller_latency_manager_->SetRttObserver([&](int64_t rtt) {
    MutexLock lock(&mutex);
    caller_rtts.push_back(rtt);
    RTC_LOG(LS_INFO) << "Caller RTT sample: " << rtt << " ms";
  });

  latency_manager_->SetPingInterval(100);
  latency_manager_->SetRttObserver([&](int64_t rtt) {
    MutexLock lock(&mutex);
    callee_rtts.push_back(rtt);
    RTC_LOG(LS_INFO) << "Callee RTT sample: " << rtt << " ms";
  });

  ASSERT_TRUE(SetupLatencyAwarePeerConnections());
  ConnectFakeSignaling();

  caller()->AddAudioTrack();
  callee()->AddAudioTrack();

  caller()->CreateAndSetAndSignalOffer();
  ASSERT_THAT(WaitUntil([&] { return SignalingStateStable(); },
                        ::testing::IsTrue(), {.timeout = kDefaultTimeout}),
              IsRtcOk());

  constexpr size_t kSamplesEach = 5;
  // Wait for kSamplesEach for each peer.
  EXPECT_THAT(WaitUntil(
                  [&] {
                    MutexLock lock(&mutex);
                    return caller_rtts.size() >= kSamplesEach &&
                           callee_rtts.size() >= kSamplesEach;
                  },
                  ::testing::IsTrue(), {.timeout = kMaxWaitForFrames}),
              IsRtcOk());
}

}  // namespace webrtc
