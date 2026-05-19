#pragma once
// =============================================================================
// disco-io/include/udp_receiver.h
// Binds a UDP socket and feeds received datagrams to a caller-supplied callback.
// Runs its receive loop on a dedicated background thread.
// =============================================================================

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <thread>

// Forward-declare the Winsock SOCKET type without pulling in <winsock2.h> here.
#ifdef _WIN32
using NativeSocket = uintptr_t;   // matches SOCKET = UINT_PTR on Windows
static constexpr NativeSocket DISCO_INVALID_SOCKET = static_cast<NativeSocket>(~0ULL);
#endif

namespace disco_io {

/// Callback invoked on the receive thread for each datagram received.
using DatagramCallback = std::function<void(const uint8_t* data, int len)>;

class UdpReceiver {
public:
    UdpReceiver() = default;
    ~UdpReceiver();

    // Non-copyable, non-movable (owns a thread and a socket)
    UdpReceiver(const UdpReceiver&)            = delete;
    UdpReceiver& operator=(const UdpReceiver&) = delete;

    /// Start the receive thread.
    /// @param listen_addr  Local bind address; use "127.0.0.1" (default) for loopback-only.
    ///                     Pass a multicast group address to join that group automatically.
    /// @param port         UDP port to bind.
    /// @param callback     Invoked on the receive thread for each datagram.
    /// @param allowed_sender  If non-empty, only datagrams from this IP are accepted after
    ///                        the first packet has been seen.  Empty string = any sender.
    /// @return true on success, false if socket setup failed.
    bool start(const std::string& listen_addr,
               uint16_t           port,
               DatagramCallback   callback,
               const std::string& allowed_sender = {});

    /// Signal the receive thread to stop and join it.
    void stop();

    bool isRunning() const { return running_.load(std::memory_order_relaxed); }

private:
    void receiveLoop();

    NativeSocket            sock_                = DISCO_INVALID_SOCKET;
    std::thread             thread_;
    std::atomic<bool>       running_             {false};
    std::atomic<bool>       wsa_active_          {false}; // tracks WSAStartup/WSACleanup pair (see wsa_scope.h)
    std::atomic<bool>       first_packet_logged_ {false};
    std::atomic<uint32_t>   first_sender_addr_   {0};
    std::atomic<uint16_t>   first_sender_port_   {0}; // network byte order
    std::atomic<uint32_t>   allowed_sender_addr_ {0}; // 0 = any; set from first packet or explicit config
    DatagramCallback        callback_;
};

} // namespace disco_io
