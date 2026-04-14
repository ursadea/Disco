#pragma once
// =============================================================================
// disco-io/include/udp_receiver.h
// Binds a multicast UDP socket and feeds received bytes to ProtocolParser.
// Runs its receive loop on a dedicated background thread.
// Spec reference: DCS-BIOS Technical Spec §3, §14.1
// =============================================================================

#include "protocol_parser.h"

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>

// Forward-declare the Winsock SOCKET type without pulling in <winsock2.h> here.
// Including winsock2.h in a public header causes ordering issues.
#ifdef _WIN32
using NativeSocket = uintptr_t;   // matches SOCKET = UINT_PTR on Windows
static constexpr NativeSocket DISCO_INVALID_SOCKET = static_cast<NativeSocket>(~0ULL);
#endif

namespace disco_io {

class UdpReceiver {
public:
    UdpReceiver() = default;
    ~UdpReceiver();

    // Non-copyable, non-movable (owns a thread and a socket)
    UdpReceiver(const UdpReceiver&)            = delete;
    UdpReceiver& operator=(const UdpReceiver&) = delete;

    /// Start the receive thread.
    /// @param multicast_addr  Multicast group address (e.g. "239.255.50.10")
    /// @param port            UDP port to bind (e.g. 5010)
    /// @param local_iface     Local interface address for multicast join ("0.0.0.0" = OS default, works for same-machine DCS)
    /// @param parser          Non-owning pointer to the parser; must outlive this object
    /// @return true on success, false if socket setup failed
    bool start(const std::string& multicast_addr,
               uint16_t           port,
               const std::string& local_iface,
               ProtocolParser*    parser);

    /// Signal the receive thread to stop and join it.
    void stop();

    bool isRunning() const { return running_.load(std::memory_order_relaxed); }

private:
    void receiveLoop();

    NativeSocket            sock_                = DISCO_INVALID_SOCKET;
    std::thread             thread_;
    std::atomic<bool>       running_             {false};
    std::atomic<bool>       first_packet_logged_ {false};
    std::atomic<uint32_t>   first_sender_addr_   {0};
    std::atomic<uint16_t>   first_sender_port_   {0}; // network byte order
    ProtocolParser*         parser_  = nullptr;  // non-owning
};

} // namespace disco_io
