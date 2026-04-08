#pragma once
// =============================================================================
// disco-io/include/state_buffer.h
// Thread-safe 64 KB flat address-space buffer.
// The parser thread writes; the application thread reads.
// =============================================================================

#include <cstdint>
#include <shared_mutex>
#include <string>

namespace disco_io {

class StateBuffer {
public:
    StateBuffer() = default;

    // -------------------------------------------------------------------------
    // Read interfaces (may be called from any thread)
    // -------------------------------------------------------------------------

    /// Read a masked/shifted 16-bit integer from the buffer.
    /// address must be even; mask selects the bits; shift_by right-shifts the result.
    uint16_t readInt(uint16_t address, uint16_t mask, uint8_t shift_by) const;

    /// Read a fixed-length string from the buffer.
    /// Returns exactly max_length bytes (may contain nulls or spaces).
    std::string readString(uint16_t address, uint16_t max_length) const;

    // -------------------------------------------------------------------------
    // Write interface (called from the parser / receive thread)
    // -------------------------------------------------------------------------

    /// Write raw bytes into the buffer at address.
    void write(uint16_t address, const uint8_t* data, uint16_t length);

private:
    mutable std::shared_mutex   mutex_;
    uint8_t                     buffer_[65536]{};
};

} // namespace disco_io
