// =============================================================================
// disco-io/src/protocol_parser.cpp
// DCS-BIOS binary protocol state machine — spec §4.7
// =============================================================================

#include "protocol_parser.h"

#include <cstring>

namespace disco_io {

// ---------------------------------------------------------------------------
// Public
// ---------------------------------------------------------------------------

void ProtocolParser::reset()
{
    state_       = State::SyncWait;
    sync_count_  = 0;
    addr_        = 0;
    len_         = 0;
    bytes_rem_   = 0;
    data_offset_ = 0;
    first_frame_ = true;
}

void ProtocolParser::processByte(uint8_t byte)
{
    switch (state_) {

    // -----------------------------------------------------------------------
    // SYNC_WAIT: collect 4 consecutive 0x55 bytes
    // -----------------------------------------------------------------------
    case State::SyncWait:
        if (byte == 0x55) {
            if (++sync_count_ == 4) {
                sync_count_ = 0;
                onFrameSync();
                state_ = State::AddrLow;
            }
        } else {
            sync_count_ = 0;
        }
        break;

    // -----------------------------------------------------------------------
    // ADDR_LOW / ADDR_HIGH: read 16-bit little-endian address
    // -----------------------------------------------------------------------
    case State::AddrLow:
        addr_  = static_cast<uint16_t>(byte);
        state_ = State::AddrHigh;
        break;

    case State::AddrHigh:
        addr_ |= static_cast<uint16_t>(byte << 8);
        state_ = State::LenLow;
        break;

    // -----------------------------------------------------------------------
    // LEN_LOW / LEN_HIGH: read 16-bit little-endian length
    // -----------------------------------------------------------------------
    case State::LenLow:
        len_   = static_cast<uint16_t>(byte);
        state_ = State::LenHigh;
        break;

    case State::LenHigh:
        len_ |= static_cast<uint16_t>(byte << 8);

        // Spec: addr==0x5555 && len==0x5555 is treated as a sync sentinel
        if (addr_ == 0x5555 && len_ == 0x5555) {
            onFrameSync();
            state_ = State::AddrLow;
            break;
        }

        if (len_ == 0) {
            // Empty record — stay in address-reading mode
            state_ = State::AddrLow;
            break;
        }

        bytes_rem_   = len_;
        data_offset_ = 0;
        state_       = State::Data;
        break;

    // -----------------------------------------------------------------------
    // DATA: accumulate bytes; fire write_cb_ when the record is complete
    // -----------------------------------------------------------------------
    case State::Data:
        data_buf_[data_offset_++] = byte;
        if (--bytes_rem_ == 0) {
            if (write_cb_) {
                write_cb_(addr_, data_buf_, len_);
            }
            state_ = State::AddrLow;
        }
        break;

    } // switch
}

// ---------------------------------------------------------------------------
// Private
// ---------------------------------------------------------------------------

void ProtocolParser::onFrameSync()
{
    // The DCS-BIOS sync sentinel marks the START of a new frame.  All data
    // records written since the previous sentinel belong to the *prior* frame
    // and are now fully committed to the buffer.  We therefore fire user
    // callbacks here — they read data that is complete — rather than at the
    // beginning of the frame (before any records are written).
    //
    // Exception: the very first sentinel has no preceding data, so skip it.
    if (first_frame_) {
        first_frame_ = false;
        return;
    }

    if (sync_cb_) {
        sync_cb_();
    }
}

} // namespace disco_io
