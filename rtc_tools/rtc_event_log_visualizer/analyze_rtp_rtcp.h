/*
 *  Copyright (c) 2026 The WebRTC project authors. All Rights Reserved.
 *
 *  Use of this source code is governed by a BSD-style license
 *  that can be found in the LICENSE file in the root of the source
 *  tree. An additional intellectual property rights grant can be found
 *  in the file PATENTS.  All contributing project authors may
 *  be found in the AUTHORS file in the root of the source tree.
 */

#ifndef RTC_TOOLS_RTC_EVENT_LOG_VISUALIZER_ANALYZE_RTP_RTCP_H_
#define RTC_TOOLS_RTC_EVENT_LOG_VISUALIZER_ANALYZE_RTP_RTCP_H_

#include <string>

#include "api/function_view.h"
#include "logging/rtc_event_log/rtc_event_log_parser.h"
#include "modules/rtp_rtcp/source/rtcp_packet/report_block.h"
#include "rtc_tools/rtc_event_log_visualizer/analyzer_common.h"
#include "rtc_tools/rtc_event_log_visualizer/plot_base.h"

namespace webrtc {

void CreatePacketGraph(const ParsedRtcEventLog& parsed_log,
                       const AnalyzerConfig& config,
                       PacketDirection direction,
                       Plot* plot);

void CreateRtcpTypeGraph(const ParsedRtcEventLog& parsed_log,
                         const AnalyzerConfig& config,
                         PacketDirection direction,
                         Plot* plot);

void CreateAccumulatedPacketsGraph(const ParsedRtcEventLog& parsed_log,
                                   const AnalyzerConfig& config,
                                   PacketDirection direction,
                                   Plot* plot);

void CreatePacketRateGraph(const ParsedRtcEventLog& parsed_log,
                           const AnalyzerConfig& config,
                           PacketDirection direction,
                           Plot* plot);

void CreateTotalPacketRateGraph(const ParsedRtcEventLog& parsed_log,
                                const AnalyzerConfig& config,
                                PacketDirection direction,
                                Plot* plot);

void CreateStreamBitrateGraph(const ParsedRtcEventLog& parsed_log,
                              const AnalyzerConfig& config,
                              PacketDirection direction,
                              Plot* plot);

void CreateBitrateAllocationGraph(const ParsedRtcEventLog& parsed_log,
                                  const AnalyzerConfig& config,
                                  PacketDirection direction,
                                  Plot* plot);

void CreateSequenceNumberGraph(const ParsedRtcEventLog& parsed_log,
                               const AnalyzerConfig& config,
                               Plot* plot);

void CreateTimestampGraph(const ParsedRtcEventLog& parsed_log,
                          const AnalyzerConfig& config,
                          PacketDirection direction,
                          Plot* plot);

void CreateSenderAndReceiverReportPlot(
    const ParsedRtcEventLog& parsed_log,
    const AnalyzerConfig& config,
    PacketDirection direction,
    FunctionView<float(const rtcp::ReportBlock&)> fy,
    std::string title,
    std::string yaxis_label,
    Plot* plot);

float GetHighestSeqNumber(const rtcp::ReportBlock& block);

float GetFractionLost(const rtcp::ReportBlock& block);

float GetCumulativeLost(const rtcp::ReportBlock& block);

float DelaySinceLastSr(const rtcp::ReportBlock& block);

}  // namespace webrtc

#endif  // RTC_TOOLS_RTC_EVENT_LOG_VISUALIZER_ANALYZE_RTP_RTCP_H_
