// =============================================================================
// disco-io/src/state_buffer.cpp
// =============================================================================

#include "state_buffer.h"

#include <algorithm>
#include <cstring>

namespace disco_io {

uint16_t StateBuffer::readInt(uint16_t address, uint16_t mask, uint8_t shift_by) const
{
    std::shared_lock lock(mutex_);
    uint16_t word = 0;
    // Safe little-endian read regardless of alignment
    std::memcpy(&word, buffer_ + address, sizeof(word));
    return static_cast<uint16_t>((word & mask) >> shift_by);
}

std::string StateBuffer::readString(uint16_t address, uint16_t max_length) const
{
    std::shared_lock lock(mutex_);
    return std::string(reinterpret_cast<const char*>(buffer_ + address),
                       static_cast<std::size_t>(max_length));
}

void StateBuffer::write(uint16_t address, const uint8_t* data, uint16_t length)
{
    std::unique_lock lock(mutex_);
    std::memcpy(buffer_ + address, data, static_cast<std::size_t>(length));
}

} // namespace disco_io
