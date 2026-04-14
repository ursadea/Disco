// =============================================================================
// disco-io/src/udp_receiver.cpp
// Multicast UDP socket + receive thread → ProtocolParser
// Spec reference: DCS-BIOS Technical Spec §3
// =============================================================================

// Must include winsock2 before windows.h
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")

#include "udp_receiver.h"

#include <array>
#include <cstring>
#include <stdexcept>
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

bool UdpReceiver::start(const std::string& multicast_addr,
                        uint16_t           port,
                        const std::string& local_iface,
                        ProtocolParser*    parser)
{
    if (running_.load()) {
        return false; // already running
    }

    parser_ = parser;

    // --- Init Winsock (idempotent — safe to call multiple times) ---
    WSADATA wsaData{};
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "[disco-io] WSAStartup failed\n";
        return false;
    }

    // --- Create UDP socket ---
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) {
        std::cerr << "[disco-io] socket() failed: " << WSAGetLastError() << "\n";
        WSACleanup();
        return false;
    }

    // --- SO_REUSEADDR ---
    int reuse = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    // --- Bind to INADDR_ANY:port ---
    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons(port);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "[disco-io] bind() failed: " << WSAGetLastError() << "\n";
        closesocket(s);
        WSACleanup();
        return false;
    }

    // --- Join multicast group on local_iface ---
    ip_mreq mreq{};
    mreq.imr_multiaddr.s_addr = inet_addr(multicast_addr.c_str());
    mreq.imr_interface.s_addr = inet_addr(local_iface.c_str());

    if (setsockopt(s, IPPROTO_IP, IP_ADD_MEMBERSHIP,
                   reinterpret_cast<const char*>(&mreq), sizeof(mreq)) == SOCKET_ERROR) {
        std::cerr << "[disco-io] IP_ADD_MEMBERSHIP failed: " << WSAGetLastError() << "\n";
        closesocket(s);
        WSACleanup();
        return false;
    }

    std::cout << "[disco-io] UdpReceiver: joined multicast " << multicast_addr
              << ":" << port
              << " on interface " << local_iface
              << " (0.0.0.0 = OS default adapter)\n";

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

    // Closing the socket unblocks recvfrom()
    if (sock_ != DISCO_INVALID_SOCKET) {
        closesocket(static_cast<SOCKET>(sock_));
        sock_ = DISCO_INVALID_SOCKET;
    }

    if (thread_.joinable()) {
        thread_.join();
    }
    WSACleanup();
}

// ---------------------------------------------------------------------------
// receiveLoop() — runs on receive_thread_
// ---------------------------------------------------------------------------

void UdpReceiver::receiveLoop()
{
    constexpr int kBufSize = 65536;
    std::array<uint8_t, kBufSize> buf{};

    while (running_.load(std::memory_order_relaxed)) {
        sockaddr_in from{};
        int from_len = sizeof(from);

        int received = recvfrom(static_cast<SOCKET>(sock_),
                                reinterpret_cast<char*>(buf.data()),
                                kBufSize, 0,
                                reinterpret_cast<sockaddr*>(&from),
                                &from_len);

        if (received == SOCKET_ERROR) {
            // Either we were told to stop (socket closed) or a real error
            if (!running_.load()) break;
            int err = WSAGetLastError();
            std::cerr << "[disco-io] recvfrom error: " << err << "\n";
            break;
        }

        // Log the first packet so it is easy to confirm DCS is actually sending.
        // Also warn if subsequent packets arrive from a different IP — that usually
        // means DCS-BIOS (or another tool) is sending to the same multicast group
        // and port, contaminating the stream.
        {
            char from_ip[INET_ADDRSTRLEN] = {};
            inet_ntop(AF_INET, &from.sin_addr, from_ip, sizeof(from_ip));

            if (!first_packet_logged_.exchange(true)) {
                first_sender_addr_ = from.sin_addr.s_addr;
                first_sender_port_ = from.sin_port; // network byte order
                std::cout << "[disco-io] UdpReceiver: first UDP packet received ("
                          << received << " bytes from " << from_ip << ":"
                          << ntohs(from.sin_port) << ")\n";
            } else if (from.sin_addr.s_addr != first_sender_addr_ ||
                       from.sin_port        != first_sender_port_) {
                std::cerr << "[disco-io] WARNING: packet from unexpected sender "
                          << from_ip << ":" << ntohs(from.sin_port)
                          << " (" << received << " bytes) — possible port collision "
                          << "with DCS-BIOS or another tool on the same multicast port\n";
            }
        }

        if (parser_) {
            parser_->processDatagram(buf.data(), received);
        }
    }
}

} // namespace disco_io
