#include "dcs/DCSBIOSInterface.h"

// Platform socket includes — kept in the .cpp so they don't pollute headers
#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  define NOMINMAX          // prevent windows.h from defining min/max macros
#  include <winsock2.h>
#  include <ws2tcpip.h>
   using SockHandle = SOCKET;
   static constexpr SockHandle kInvalid = INVALID_SOCKET;
#  define CLOSE_SOCK(s)  closesocket(s)
#else
#  include <sys/socket.h>
#  include <netinet/in.h>
#  include <arpa/inet.h>
#  include <unistd.h>
#  include <sys/time.h>
   using SockHandle = int;
   static constexpr SockHandle kInvalid = -1;
#  define CLOSE_SOCK(s)  close(s)
#endif

#include <cstring>
#include <sstream>
#include <iomanip>
#include <iostream>
#include <vector>
#include <algorithm>

namespace disco {

// ─────────────────────────────────────────────────────────────────────────────
//  Helpers
// ─────────────────────────────────────────────────────────────────────────────

std::string DCSBIOSInterface::ToHex4(uint16_t v) {
    std::ostringstream oss;
    oss << std::uppercase << std::hex << std::setw(4) << std::setfill('0') << v;
    return oss.str();
}

// Convenience cast: stored uintptr_t / int → SockHandle
static inline SockHandle toSock(uintptr_t h) {
    return static_cast<SockHandle>(h);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Constructor / Destructor
// ─────────────────────────────────────────────────────────────────────────────

DCSBIOSInterface::DCSBIOSInterface(UIEventQueue& queue)
    : uiQueue_(queue)
    , lastFrameTime_(std::chrono::steady_clock::now())
{}

DCSBIOSInterface::~DCSBIOSInterface() {
    Shutdown();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Initialize
// ─────────────────────────────────────────────────────────────────────────────

bool DCSBIOSInterface::Initialize(const std::string& exportAddr,
                                   uint16_t            exportPort,
                                   const std::string& importAddr,
                                   uint16_t            importPort)
{
    importAddr_ = importAddr;
    importPort_ = importPort;

#ifdef _WIN32
    if (!wsaInit_) {
        WSADATA wsa{};
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
            std::cerr << "[DCSBIOSInterface] WSAStartup failed\n";
            return false;
        }
        wsaInit_ = true;
    }
#endif

    // ── Receive socket (UDP multicast) ────────────────────────────────────────
    SockHandle rSock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (rSock == kInvalid) {
        std::cerr << "[DCSBIOSInterface] Failed to create receive socket\n";
        return false;
    }

    // Allow multiple apps to bind the same port (e.g. DCS-BIOS cockpit export viewer)
    int reuse = 1;
    setsockopt(rSock, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in local{};
    local.sin_family      = AF_INET;
    local.sin_port        = htons(exportPort);
    local.sin_addr.s_addr = INADDR_ANY;

    if (bind(rSock, reinterpret_cast<sockaddr*>(&local), sizeof(local)) != 0) {
        std::cerr << "[DCSBIOSInterface] bind() failed on port " << exportPort << "\n";
        CLOSE_SOCK(rSock);
        return false;
    }

    // Join multicast group so we receive DCS-BIOS broadcast frames
    ip_mreq mreq{};
    inet_pton(AF_INET, exportAddr.c_str(), &mreq.imr_multiaddr);
    mreq.imr_interface.s_addr = INADDR_ANY;
    if (setsockopt(rSock, IPPROTO_IP, IP_ADD_MEMBERSHIP,
                   reinterpret_cast<const char*>(&mreq), sizeof(mreq)) != 0) {
        // Non-fatal on loopback interfaces — unicast may still work
        std::cerr << "[DCSBIOSInterface] IP_ADD_MEMBERSHIP failed (VPN/loopback?)\n";
    }

    // Receive timeout so the thread can check running_ without blocking forever
#ifdef _WIN32
    DWORD rcvTimeout = 500;  // milliseconds
    setsockopt(rSock, SOL_SOCKET, SO_RCVTIMEO,
               reinterpret_cast<const char*>(&rcvTimeout), sizeof(rcvTimeout));
#else
    struct timeval tv{ 0, 500000 };  // 500 ms
    setsockopt(rSock, SOL_SOCKET, SO_RCVTIMEO,
               reinterpret_cast<const char*>(&tv), sizeof(tv));
#endif

    recvSocket_ = static_cast<uintptr_t>(rSock);

    // ── Send socket (UDP unicast, app → DCS) ──────────────────────────────────
    SockHandle sSock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sSock == kInvalid) {
        std::cerr << "[DCSBIOSInterface] Failed to create send socket\n";
        CLOSE_SOCK(rSock);
        return false;
    }
    sendSocket_ = static_cast<uintptr_t>(sSock);

    // ── Start receiver thread ─────────────────────────────────────────────────
    running_ = true;
    lastFrameTime_ = std::chrono::steady_clock::now();
    recvThread_ = std::thread(&DCSBIOSInterface::ReceiverThread, this);

    std::cout << "[DCSBIOSInterface] Listening on " << exportAddr << ":" << exportPort
              << "  →  sending to " << importAddr << ":" << importPort << "\n";
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Shutdown
// ─────────────────────────────────────────────────────────────────────────────

void DCSBIOSInterface::Shutdown() {
    if (!running_.exchange(false)) return;  // already stopped

    if (recvThread_.joinable()) recvThread_.join();

#ifdef _WIN32
    if (recvSocket_ != ~uintptr_t{0}) {
        CLOSE_SOCK(toSock(recvSocket_));
        recvSocket_ = ~uintptr_t{0};
    }
    if (sendSocket_ != ~uintptr_t{0}) {
        CLOSE_SOCK(toSock(sendSocket_));
        sendSocket_ = ~uintptr_t{0};
    }
    if (wsaInit_) {
        WSACleanup();
        wsaInit_ = false;
    }
#else
    if (recvSocket_ != -1) { CLOSE_SOCK(recvSocket_); recvSocket_ = -1; }
    if (sendSocket_ != -1) { CLOSE_SOCK(sendSocket_); sendSocket_ = -1; }
#endif

    std::cout << "[DCSBIOSInterface] Shutdown complete\n";
}

// ─────────────────────────────────────────────────────────────────────────────
//  Receiver thread
// ─────────────────────────────────────────────────────────────────────────────

void DCSBIOSInterface::ReceiverThread() {
    constexpr size_t kBufSize = 65536;
    std::vector<uint8_t> buf(kBufSize);

    while (running_) {
        int n = recv(toSock(recvSocket_),
                     reinterpret_cast<char*>(buf.data()),
                     static_cast<int>(kBufSize), 0);

        if (n <= 0) {
            // Timeout or transient error — run connection watchdog
            auto now = std::chrono::steady_clock::now();
            if (connected_.load() && (now - lastFrameTime_) > kTimeoutMs) {
                UpdateConnectionStatus(false);
            }
            continue;
        }

        lastFrameTime_ = std::chrono::steady_clock::now();

        if (!connected_.load()) {
            UpdateConnectionStatus(true);
        }

        ProcessFrame(buf.data(), static_cast<size_t>(n));
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Frame parser — DCS-BIOS binary protocol
//
//  Frame layout (may appear multiple times in one UDP datagram):
//    sync word : 0x55 0x55 0x55 0x55
//    then N tuples of:
//      address : uint16 LE
//      count   : uint16 LE  (byte length of data that follows)
//      data    : count bytes, pairs of uint16 LE values for integer addresses
// ─────────────────────────────────────────────────────────────────────────────

void DCSBIOSInterface::ProcessFrame(const uint8_t* buf, size_t len) {
    static constexpr uint8_t kSync[4] = { 0x55, 0x55, 0x55, 0x55 };

    size_t i = 0;
    while (i < len) {
        // ── Locate sync word ──────────────────────────────────────────────────
        if (i + 4 <= len && std::memcmp(&buf[i], kSync, 4) == 0) {
            i += 4;
            continue;
        }

        // ── Need 4 bytes for the address + count header ───────────────────────
        if (i + 4 > len) break;

        uint16_t address = static_cast<uint16_t>(buf[i])
                         | (static_cast<uint16_t>(buf[i + 1]) << 8);
        uint16_t count   = static_cast<uint16_t>(buf[i + 2])
                         | (static_cast<uint16_t>(buf[i + 3]) << 8);
        i += 4;

        if (i + count > len) break;  // truncated — skip rest of datagram

        // ── Process integer data (2-byte pairs) ───────────────────────────────
        // IMPORTANT: invoke callbacks OUTSIDE stateMutex_ to avoid deadlocks.
        // Some callbacks call back into DCSBIOSInterface (e.g. GetAircraftName)
        // which also takes stateMutex_.
        for (uint16_t j = 0; j + 1 < count; j += 2) {
            uint16_t addr = static_cast<uint16_t>(address + j);
            uint16_t data = static_cast<uint16_t>(buf[i + j])
                          | (static_cast<uint16_t>(buf[i + j + 1]) << 8);

            AddressCallback cb;
            {
                std::lock_guard<std::mutex> lk(stateMutex_);
                state_[addr] = data;

                auto it = callbacks_.find(addr);
                if (it != callbacks_.end()) {
                    cb = it->second;
                }
            }

            if (cb) {
                cb(addr, data);
            }
        }

        // ── Aircraft name lives at address range [0x0000, 0x0018) ────────────
        // DCS-BIOS may deliver this string in partial 2-byte/4-byte chunks,
        // so process any overlapping chunk, not just a full 16-byte block.
        constexpr uint16_t kAircraftNameAddr = 0x0000;
        constexpr uint16_t kAircraftNameMaxLen = 24;
        if (address < (kAircraftNameAddr + kAircraftNameMaxLen) &&
            static_cast<uint32_t>(address) + count > kAircraftNameAddr) {
            MaybeUpdateAircraftName(address, &buf[i], count);
        }

        // IMPORTANT: Do not route inbound export stream frames to the Debug tab.
        // The Debug DCS-BIOS textbox is reserved for outbound command traffic only
        // (see SendControl()).

        i += count;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Aircraft name extraction
// ─────────────────────────────────────────────────────────────────────────────

void DCSBIOSInterface::MaybeUpdateAircraftName(uint16_t address, const uint8_t* data, uint16_t count) {
    constexpr uint16_t kAircraftNameAddr = 0x0000;
    constexpr uint16_t kMaxLen = 24;

    bool changed = false;
    std::string newName;

    {
        std::lock_guard<std::mutex> lk(stateMutex_);

        // Copy only bytes that overlap AircraftName range [0, 24).
        for (uint16_t i = 0; i < count; ++i) {
            const uint16_t abs = static_cast<uint16_t>(address + i);
            if (abs >= kAircraftNameAddr && abs < (kAircraftNameAddr + kMaxLen)) {
                aircraftNameBytes_[abs - kAircraftNameAddr] = static_cast<char>(data[i]);
            }
        }

        // Enforce null-termination for safe string construction.
        aircraftNameBytes_[kMaxLen] = '\0';

        // Extract up to first NUL/control char.
        size_t n = 0;
        while (n < kMaxLen) {
            const unsigned char c = static_cast<unsigned char>(aircraftNameBytes_[n]);
            if (c == 0 || c < 0x20) break;
            ++n;
        }

        if (n == 0) {
            return;
        }

        newName.assign(aircraftNameBytes_.data(), n);

        if (aircraftName_ != newName) {
            aircraftName_ = newName;
            changed = true;
        }
    }

    if (changed) {
        UIEvent ev;
        ev.type = UIEventType::DCS_CONNECTION_CHANGE;
        ev.flag = true;
        ev.text = newName;
        uiQueue_.Push(ev);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Connection status
// ─────────────────────────────────────────────────────────────────────────────

void DCSBIOSInterface::UpdateConnectionStatus(bool connected) {
    connected_.store(connected);

    std::string name;
    {
        std::lock_guard<std::mutex> lk(stateMutex_);
        name = aircraftName_;
    }

    UIEvent ev;
    ev.type = UIEventType::DCS_CONNECTION_CHANGE;
    ev.flag = connected;
    ev.text = connected ? name : "";
    uiQueue_.Push(ev);

    std::cout << "[DCSBIOSInterface] DCS " << (connected ? "connected" : "disconnected")
              << (connected && !name.empty() ? " (" + name + ")" : "") << "\n";
}

// ─────────────────────────────────────────────────────────────────────────────
//  SendControl (app → DCS)
// ─────────────────────────────────────────────────────────────────────────────

bool DCSBIOSInterface::SendControl(const std::string& controlId,
                                    const std::string& value)
{
#ifdef _WIN32
    if (sendSocket_ == ~uintptr_t{0}) return false;
#else
    if (sendSocket_ == -1) return false;
#endif

    std::string msg = controlId + " " + value + "\n";

    sockaddr_in dest{};
    dest.sin_family = AF_INET;
    dest.sin_port   = htons(importPort_);
    inet_pton(AF_INET, importAddr_.c_str(), &dest.sin_addr);

    int sent = sendto(toSock(sendSocket_),
                      msg.c_str(), static_cast<int>(msg.size()), 0,
                      reinterpret_cast<const sockaddr*>(&dest), sizeof(dest));

    const bool ok = sent == static_cast<int>(msg.size());
    if (ok) {
        UIEvent ev;
        ev.type = UIEventType::BIOS_DEBUG_LINE;
        ev.text = controlId + " " + value;
        uiQueue_.PushBounded(std::move(ev), kMaxUiDebugBacklog);
    }

    return ok;
}

// ─────────────────────────────────────────────────────────────────────────────
//  State queries
// ─────────────────────────────────────────────────────────────────────────────

uint16_t DCSBIOSInterface::GetIntegerValue(uint16_t address) const {
    std::lock_guard<std::mutex> lk(stateMutex_);
    auto it = state_.find(address);
    return (it != state_.end()) ? it->second : 0;
}

std::string DCSBIOSInterface::GetAircraftName() const {
    std::lock_guard<std::mutex> lk(stateMutex_);
    return aircraftName_;
}

void DCSBIOSInterface::RegisterAddressCallback(uint16_t address, AddressCallback cb) {
    callbacks_[address] = std::move(cb);
}

} // namespace disco
