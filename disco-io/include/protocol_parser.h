#pragma once
// =============================================================================
// disco-io/include/protocol_parser.h
// Plain-text UDP datagram parser.
//
// Each UDP datagram is one complete frame containing TAB-separated KEY:VALUE
// tokens followed by a newline, e.g.:
//   _UPDATE_COUNTER:42\tALT_MSL_FT:57737\tIAS_KTS:270\t_ACFT_NAME:F-4E-45MC\n
//
// Keys match control identifiers in the F-4E.json registry.
// No state machine needed — UDP datagrams are atomic so each call to
// processDatagram() receives exactly one complete frame.
// =============================================================================

#include <cstdint>
#include <functional>
#include <string>

namespace disco_io {

class ProtocolParser {
public:
    // -------------------------------------------------------------------------
    // Callback types
    // -------------------------------------------------------------------------

    /// Called for each KEY:VALUE token found in a datagram.
    /// key   — control identifier (e.g. "ALT_MSL_FT")
    /// value — string representation of the value (e.g. "57737")
    using WriteCb     = std::function<void(const std::string& key, const std::string& value)>;

    /// Called once per datagram after all tokens have been dispatched.
    using FrameSyncCb = std::function<void()>;

    ProtocolParser() = default;

    // -------------------------------------------------------------------------
    // Configuration
    // -------------------------------------------------------------------------

    void setWriteCallback    (WriteCb     cb) { write_cb_ = std::move(cb); }
    void setFrameSyncCallback(FrameSyncCb cb) { sync_cb_  = std::move(cb); }

    // -------------------------------------------------------------------------
    // Process a complete UDP datagram (one frame).
    // Parses all KEY:VALUE tokens and fires write_cb_ for each, then fires
    // sync_cb_ once (only if at least one token was recognized).
    // Safe to call concurrently with setWriteCallback/setFrameSyncCallback
    // provided callbacks are set before the receive thread starts.
    // -------------------------------------------------------------------------

    void processDatagram(const uint8_t* data, int length);

    /// No-op for the text protocol; kept for API compatibility.
    void reset() {}

private:
    WriteCb     write_cb_;
    FrameSyncCb sync_cb_;
};

} // namespace disco_io
