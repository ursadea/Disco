#pragma once
// =============================================================================
// disco-io/include/command_sender.h
// Sends plain-text commands to DCS via UDP (port 7778).
// Stateless: each call formats "<ID> <ARG>\n" and sends in a single sendto().
// Spec reference: DCS-BIOS Technical Spec §5
// =============================================================================

#include <cstdint>
#include <string>

// Forward-declare Winsock types to avoid header ordering issues
#ifdef _WIN32
using NativeSockAddr = struct sockaddr_in;
#endif

namespace disco_io {

class CommandSender {
public:
    CommandSender() = default;
    ~CommandSender();

    // Non-copyable
    CommandSender(const CommandSender&)            = delete;
    CommandSender& operator=(const CommandSender&) = delete;

    /// Open a UDP socket and configure the destination.
    /// @param host  Destination IP address (default "127.0.0.1")
    /// @param port  Destination port (default 7778)
    /// @return true on success
    bool init(const std::string& host = "127.0.0.1",
              uint16_t           port = 7778);

    /// Close the socket.
    void shutdown();

    // -------------------------------------------------------------------------
    // Command methods
    // -------------------------------------------------------------------------

    /// set_state — sends "<id> <value>\n"
    void setState(const std::string& id, int value);

    /// fixed_step — sends "<id> INC\n" or "<id> DEC\n"
    void fixedStep(const std::string& id, bool increment);

    /// variable_step — sends "<id> +<delta>\n" or "<id> -<delta>\n"
    void variableStep(const std::string& id, int delta);

    /// action — sends "<id> <arg>\n"  (default arg = "TOGGLE")
    void action(const std::string& id, const std::string& arg = "TOGGLE");

private:
    void send(const std::string& id, const std::string& arg);

    uintptr_t   sock_ = ~static_cast<uintptr_t>(0); // INVALID_SOCKET
    bool        initialized_ = false;

    // Store destination as raw bytes to avoid pulling in winsock headers here
    uint32_t    dest_addr_ = 0;       // network-byte-order sin_addr
    uint16_t    dest_port_ = 0;       // network-byte-order sin_port
};

} // namespace disco_io
