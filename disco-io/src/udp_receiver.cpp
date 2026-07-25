// =============================================================================
// disco-io/src/udp_receiver.cpp
// UDP socket + receive thread → DatagramCallback
// =============================================================================

#include "platform_socket.h"
#include "udp_receiver.h"

#include <array>
#include <cstring>
#include <iostream>

namespace disco_io {

// ---------------------------------------------------------------------------
// Destructor
// ---------------------------------------------------------------------------

UdpReceiver::~UdpReceiver()
{
    stop();
}

// ---------------------------------------------------------------------------
// start()
// ---------------------------------------------------------------------------

bool UdpReceiver::start(const std::string& listen_addr,
                        uint16_t           port,
                        DatagramCallback   callback,
                        const std::string& allowed_sender)
{
    if (running_.load()) {
        return false; // already running
    }

    callback_ = std::move(callback);

    // Pre-configure allowed sender if an explicit IP was supplied.
    // When empty, the first packet's source IP becomes the allowed sender.
    if (!allowed_sender.empty()) {
        in_addr allowed_in{};
        if (inet_pton(AF_INET, allowed_sender.c_str(), &allowed_in) == 1) {
            allowed_sender_addr_.store(allowed_in.s_addr, std::memory_order_relaxed);
        } else {
            std::cerr << "[disco-io] UdpReceiver: invalid allowed_sender '" << allowed_sender << "' — ignored\n";
        }
    }

    // --- Init socket subsystem ---
    if (!SocketInit()) {
        std::cerr << "[disco-io] UdpReceiver: socket subsystem init failed\n";
        return false;
    }

    // --- Create UDP socket ---
    SocketType s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == InvalidSocket) {
        std::cerr << "[disco-io] socket() failed: " << SocketLastError() << "\n";
        SocketCleanup();
        return false;
    }

    // --- SO_REUSEADDR ---
    int reuse = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    // --- Parse listen address ---
    in_addr listen_in_addr{};
    int pton_result = inet_pton(AF_INET, listen_addr.c_str(), &listen_in_addr);
    if (pton_result != 1) {
        std::cerr << "[disco-io] invalid listen_addr '" << listen_addr << "'\n";
        CloseSocket(s);
        SocketCleanup();
        return false;
    }

    // --- Bind to listen_addr:port ---
    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons(port);
    addr.sin_addr.s_addr = listen_in_addr.s_addr;

    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SocketError) {
        std::cerr << "[disco-io] bind() failed: " << SocketLastError() << "\n";
        CloseSocket(s);
        SocketCleanup();
        return false;
    }

    // --- Short read timeout so stop() can be responsive without relying on
    //     close() unblocking recvfrom() from another thread (POSIX portability).
    {
        timeval tv{};
        tv.tv_usec = 100000; // 100 ms
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO,
                   reinterpret_cast<const char*>(&tv), sizeof(tv));
    }

    // --- Optionally join multicast group if listen_addr is a multicast address ---
    uint32_t addr_n = listen_in_addr.s_addr;
    // Multicast range: 224.0.0.0 – 239.255.255.255  (first byte 0xE0–0xEF)
    uint8_t first_byte = static_cast<uint8_t>(ntohl(addr_n) >> 24);
    if (first_byte >= 0xE0 && first_byte <= 0xEF) {
        ip_mreq mreq{};
        mreq.imr_multiaddr.s_addr = addr_n;
        mreq.imr_interface.s_addr = INADDR_ANY;

        if (setsockopt(s, IPPROTO_IP, IP_ADD_MEMBERSHIP,
                       reinterpret_cast<const char*>(&mreq), sizeof(mreq)) == SocketError) {
            std::cerr << "[disco-io] IP_ADD_MEMBERSHIP failed: " << SocketLastError() << "\n";
            CloseSocket(s);
            SocketCleanup();
            return false;
        }
        std::cout << "[disco-io] UdpReceiver: joined multicast " << listen_addr
                  << ":" << port << "\n";
    } else {
        std::cout << "[disco-io] UdpReceiver: listening on " << listen_addr << ":" << port << "\n";
    }

    sock_    = static_cast<NativeSocket>(s);
    running_ = true;

    thread_ = std::thread(&UdpReceiver::receiveLoop, this);
    return true;
}

// ---------------------------------------------------------------------------
// stop()
// ---------------------------------------------------------------------------

void UdpReceiver::stop()
{
    if (!running_.exchange(false)) {
        return; // already stopped
    }

    // Closing the socket unblocks recvfrom() on some platforms.
    // The 100 ms SO_RCVTIMEO fallback handles platforms where it doesn't.
    if (sock_ != DISCO_INVALID_SOCKET) {
        CloseSocket(static_cast<SocketType>(sock_));
        sock_ = DISCO_INVALID_SOCKET;
    }

    if (thread_.joinable()) {
        thread_.join();
    }
    SocketCleanup();
}

// ---------------------------------------------------------------------------
// receiveLoop() — runs on receive thread
// ---------------------------------------------------------------------------

void UdpReceiver::receiveLoop()
{
    constexpr int kBufSize = 65536;
    std::array<uint8_t, kBufSize> buf{};

    while (running_.load(std::memory_order_relaxed)) {
        sockaddr_in from{};
        socklen_t from_len = sizeof(from);

        ssize_t received = recvfrom(static_cast<SocketType>(sock_),
                                    reinterpret_cast<char*>(buf.data()),
                                    kBufSize, 0,
                                    reinterpret_cast<sockaddr*>(&from),
                                    &from_len);

        if (received == SocketError) {
            int err = SocketLastError();
#ifdef _WIN32
            if (err == WSAEWOULDBLOCK) {
                continue; // read timeout, check running_ at top of loop
            }
#else
            if (err == EAGAIN || err == EWOULDBLOCK) {
                continue; // read timeout, check running_ at top of loop
            }
#endif
            if (!running_.load()) break;
            std::cerr << "[disco-io] recvfrom error: " << err << "\n";
            break;
        }

        // Log first packet and lock in sender IP for subsequent validation.
        if (!first_packet_logged_.exchange(true)) {
            char from_ip[INET_ADDRSTRLEN] = {};
            inet_ntop(AF_INET, &from.sin_addr, from_ip, sizeof(from_ip));
            first_sender_addr_.store(from.sin_addr.s_addr, std::memory_order_relaxed);
            first_sender_port_ = from.sin_port;
            // If no explicit allowed_sender was configured, lock to first sender now.
            if (allowed_sender_addr_.load(std::memory_order_relaxed) == 0) {
                allowed_sender_addr_.store(from.sin_addr.s_addr, std::memory_order_relaxed);
            }
            std::cout << "[disco-io] UdpReceiver: first UDP packet received ("
                      << received << " bytes from " << from_ip << ":"
                      << ntohs(from.sin_port) << "); sender locked\n";
        } else {
            // Enforce sender allowlist — drop packets from unexpected sources.
            uint32_t allowed = allowed_sender_addr_.load(std::memory_order_relaxed);
            if (allowed != 0 && from.sin_addr.s_addr != allowed) {
                char from_ip[INET_ADDRSTRLEN] = {};
                inet_ntop(AF_INET, &from.sin_addr, from_ip, sizeof(from_ip));
                std::cerr << "[disco-io] UdpReceiver: dropping packet from unexpected sender "
                          << from_ip << " (not allowlisted)\n";
                continue;
            }
        }

        if (callback_) {
            callback_(buf.data(), static_cast<int>(received));
        }
    }
}

} // namespace disco_io
