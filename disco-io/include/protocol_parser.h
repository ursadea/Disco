#pragma once
// =============================================================================
// disco-io/include/protocol_parser.h
// DCS-BIOS binary export protocol state machine.
// Feed bytes via processByte(); callbacks fire on write records and frame syncs.
// Spec reference: DCS-BIOS Technical Spec §4.7
// =============================================================================

#include <cstdint>
#include <functional>

namespace disco_io {

class ProtocolParser {
public:
    // -------------------------------------------------------------------------
    // Callback types
    // -------------------------------------------------------------------------

    /// Called when a write record is complete.
    /// addr   — start address of the write (always even)
    /// data   — pointer to the data bytes (valid only during the callback)
    /// len    — number of bytes (always even, >= 2)
    using WriteCb     = std::function<void(uint16_t addr, const uint8_t* data, uint16_t len)>;

    /// Called on each frame-sync sentinel (0x55 0x55 0x55 0x55).
    using FrameSyncCb = std::function<void()>;

    ProtocolParser() = default;

    // -------------------------------------------------------------------------
    // Configuration (call before processByte())
    // -------------------------------------------------------------------------

    void setWriteCallback    (WriteCb     cb) { write_cb_ = std::move(cb); }
    void setFrameSyncCallback(FrameSyncCb cb) { sync_cb_  = std::move(cb); }

    // -------------------------------------------------------------------------
    // Feed bytes (call from the receive thread for every byte in a datagram)
    // -------------------------------------------------------------------------

    void processByte(uint8_t byte);

    /// Reset to SYNC_WAIT state (e.g. after socket re-open).
    void reset();

private:
    enum class State {
        SyncWait,
        AddrLow,
        AddrHigh,
        LenLow,
        LenHigh,
        Data
    };

    State    state_       = State::SyncWait;
    uint8_t  sync_count_  = 0;
    uint16_t addr_        = 0;
    uint16_t len_         = 0;
    uint16_t bytes_rem_   = 0;
    uint16_t data_offset_ = 0;
    bool     first_frame_ = true;   // true until the second sentinel (no data before first)

    // Accumulator for the current write record (max DCS-BIOS datagram ~1024 B)
    uint8_t  data_buf_[65536]{};

    WriteCb      write_cb_;
    FrameSyncCb  sync_cb_;

    void onFrameSync();
};

} // namespace disco_io
