<!-- go/cmark -->

# Implementation Plan: RTP over QUIC (RoQ) in WebRTC

## Objective

Implement the RTP over QUIC (RoQ) protocol as specified in
`draft-ietf-quic-rtp-over-quic`. This will allow WebRTC to use QUIC as a
transport for media, providing benefits like improved congestion control
integration, reduced head-of-line blocking (via multiple streams and datagrams),
and simplified security handshake.

## Background

Traditional WebRTC uses UDP/DTLS/SRTP for media transport. RoQ replaces this
stack with QUIC, which natively handles encryption (reusing TLS 1.3) and
provides both reliable streams and unreliable datagrams.

## Proposed Architecture

### 1. QUIC Stack Integration

A new `QuicTransportInternal` interface will be added to `p2p/base/`. This
interface will wrap an underlying QUIC implementation.

- **Library:** Initially, a mock or a thin wrapper around a selected QUIC
  library (e.g., Chromium's quiche or lsquic) will be used.
- **Packet Transport:** `QuicTransportInternal` will inherit from
  `PacketTransportInternal`, allowing it to run over `IceTransportInternal`.

### 2. RoQ Transport Layer

A new `RoqTransport` class (inheriting from `RtpTransportInternal`) will be
implemented in `pc/`.

- **Encapsulation:** RTP packets will be mapped to QUIC datagrams by default for
  low latency. RTCP packets will be mapped to a dedicated QUIC stream for
  reliability.
- **Congestion Control:** `RoqTransport` will expose QUIC's congestion control
  state to WebRTC's `BandwidthEstimation` modules.
- **Multiplexing:** Support for multiplexing multiple RTP streams over a single
  QUIC connection using QUIC flow IDs.

### 3. Signaling and JSEP Integration

- **SDP Support:** Update `MediaSession` and `SdpSerializer` to support
  `UDP/QUIC/RTP/AVP`.
- **Transport Selection:** `JsepTransportController` will be updated to
  instantiate `RoqTransport` when QUIC is negotiated in the SDP.
- **Fingerprints:** Reuse existing certificate/fingerprint logic for QUIC's TLS
  1.3 handshake.

## Implementation Steps

### Phase 1: Foundation (Infrastructure)

1. **Select and Integrate QUIC Library**:
   - **Decision**: Use `quiche` (Chromium's QUIC implementation).
   - **Action**: Update `DEPS` to include the `quiche` repository in
     `third_party/quiche/src`.
   - **Action**: Add `third_party/quiche` to the WebRTC build system by
     creating/updating `BUILD.gn` files as necessary to expose relevant QUIC
     targets (e.g., `quic_core`, `quic_platform`).
2. **Define `QuicTransportInternal`**: Create the interface in
   `p2p/base/quic_transport_internal.h`.
3. **Add `QuicTransport` (Adapter)**: Implement an adapter in
   `p2p/quic/quic_transport.cc` that translates WebRTC's
   `PacketTransportInternal` calls into `quiche` QUIC sessions/datagrams.
4. **Update `DatagramConnection`**: Add `kRoQ` to
   `DatagramConnection::WireProtocol` in `api/datagram_connection.h`.

### Phase 2: RoQ Protocol

1. **Implement `RoqTransport`**:
   - Implement RTP-to-Datagram mapping.
   - Implement RTCP-to-Stream mapping.
   - Handle RoQ specific headers (if any).
2. **Unit Tests for `RoqTransport`**: Test with a fake `QuicTransportInternal`.

### Phase 3: JSEP & SDP

1. **Update `SessionDescription`**: Add fields for QUIC transport parameters.
2. **Update `MediaSession`**: Logic to generate/parse RoQ in SDP.
3. **Update `JsepTransportController`**: Create `RoqTransport` based on
   negotiated protocol.

### Phase 4: Integration & Optimization

1. **End-to-End Integration**: Hook up `RoqTransport` to the `PeerConnection`
   media engine.
2. **Congestion Control Plumbing**: Connect QUIC CC to WebRTC BWE.
3. **Interop Testing**: Verify against other RoQ implementations (if available).

## Verification Plan

### Unit Tests

- `p2p/quic/quic_transport_unittest.cc`: Test QUIC connection establishment and
  packet sending/receiving.
- `pc/roq_transport_unittest.cc`: Test RoQ encapsulation and demultiplexing.
- `pc/jsep_transport_controller_unittest.cc`: Test that `RoqTransport` is
  correctly created during SDP negotiation.

### Integration Tests

- `pc/peer_connection_roq_integrationtest.cc`: End-to-end call between two
  PeerConnections using RoQ.

## Alternatives Considered

- **SCTP-based approach:** Considered but rejected as QUIC is more suitable for
  real-time media and is the direction of the IETF RoQ draft.
- **Raw Datagram Transport:** An earlier attempt at something similar, but RoQ
  provides a more standardized way to handle RTP over QUIC.
