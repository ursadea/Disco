// =============================================================================
// disco-io/src/protocol_parser.cpp
// Plain-text UDP datagram parser.
// Each datagram is one complete frame — no state machine needed.
// =============================================================================

#include "protocol_parser.h"

namespace disco_io {

// ---------------------------------------------------------------------------
// processDatagram
//
// Parses a single UDP datagram as a line of TAB-separated KEY:VALUE tokens:
//   _UPDATE_COUNTER:42\tALT_MSL_FT:57737\tIAS_KTS:270\t_ACFT_NAME:F-4E-45MC\n
//
// For each token:
//   - Split on the first ':' to get key and value.
//   - Fire write_cb_(key, value).
//
// After all tokens, fire sync_cb_() once — but only if at least one token was
// recognised.  Datagrams with no KEY:VALUE tokens (e.g. binary garbage from
// an unknown source on the same multicast group) are silently discarded.
// ---------------------------------------------------------------------------

void ProtocolParser::processDatagram(const uint8_t* data, int length)
{
    if (!data || length <= 0) return;

    const char* p   = reinterpret_cast<const char*>(data);
    const char* end = p + length;

    bool had_token = false;

    while (p < end) {
        // Skip field separators and line terminators
        while (p < end &&
               (*p == '\t' || *p == ' ' || *p == '\n' || *p == '\r')) {
            ++p;
        }
        if (p >= end) break;

        // Find end of this token (next separator or end of buffer)
        const char* tok_start = p;
        while (p < end &&
               *p != '\t' && *p != ' ' && *p != '\n' && *p != '\r') {
            ++p;
        }
        // [tok_start, p) is a single token

        // Find the first ':' within the token
        const char* colon = tok_start;
        while (colon < p && *colon != ':') {
            ++colon;
        }

        if (colon < p) {
            // Valid KEY:VALUE token
            std::string key(tok_start, colon);
            std::string val(colon + 1, p);

            if (!key.empty()) {
                had_token = true;        // set regardless of whether write_cb_ is registered
                if (write_cb_) {
                    write_cb_(key, val);
                }
            }
        }
        // Tokens without ':' are silently skipped (binary garbage, partial data, etc.)
    }

    // Fire the frame-sync callback once per datagram, but only if we parsed
    // at least one token.  This keeps the parser silent when binary data from
    // an unknown UDP source arrives on the same multicast port.
    if (had_token && sync_cb_) {
        sync_cb_();
    }
}

} // namespace disco_io
