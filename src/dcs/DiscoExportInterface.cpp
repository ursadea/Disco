#include "dcs/DiscoExportInterface.h"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <iostream>

// WinSock2 — must be included before windows.h
#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <winsock2.h>
#  include <ws2tcpip.h>
   using socket_t = SOCKET;
#  define INVALID_SOCK INVALID_SOCKET
#  define CLOSE_SOCK   closesocket
#else
#  include <sys/socket.h>
#  include <netinet/in.h>
#  include <arpa/inet.h>
#  include <unistd.h>
#  include <fcntl.h>
   using socket_t = int;
#  define INVALID_SOCK (-1)
#  define CLOSE_SOCK   close
#endif

namespace disco {

namespace {
    inline socket_t toSock(uintptr_t h) {
        return static_cast<socket_t>(h);
    }
    inline bool sockValid(uintptr_t h) {
        return toSock(h) != static_cast<socket_t>(INVALID_SOCK);
    }
}

// =============================================================================
//  Construction / destruction
// =============================================================================

DiscoExportInterface::DiscoExportInterface(UIEventQueue* queue)
    : m_queue(queue)
{
#if defined(_WIN32)
    WSADATA wsaData{};
    WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
}

DiscoExportInterface::~DiscoExportInterface() {
    Stop();
#if defined(_WIN32)
    WSACleanup();
#endif
}

// =============================================================================
//  StartListening
// =============================================================================

bool DiscoExportInterface::StartListening(uint16_t recvPort,
                                          const std::string& sendHost,
                                          uint16_t sendPort) {
    if (m_running.load()) return true;

    m_sendHost = sendHost;
    m_sendPort = sendPort;

    // ── Receive socket ────────────────────────────────────────────────────────
    socket_t rs = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (rs == static_cast<socket_t>(INVALID_SOCK)) {
        std::cerr << "[DiscoExportInterface] socket() failed\n";
        return false;
    }

    // Allow reuse so multiple tools can listen on the same port
    int yes = 1;
    ::setsockopt(rs, SOL_SOCKET, SO_REUSEADDR,
                 reinterpret_cast<const char*>(&yes), sizeof(yes));

    // 100 ms receive timeout so the thread can check m_running and heartbeat
#if defined(_WIN32)
    DWORD tv = 100;
    ::setsockopt(rs, SOL_SOCKET, SO_RCVTIMEO,
                 reinterpret_cast<const char*>(&tv), sizeof(tv));
#else
    struct timeval tv{ 0, 100'000 };
    ::setsockopt(rs, SOL_SOCKET, SO_RCVTIMEO,
                 reinterpret_cast<const char*>(&tv), sizeof(tv));
#endif

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons(recvPort);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (::bind(rs, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        std::cerr << "[DiscoExportInterface] bind() on port " << recvPort << " failed\n";
        CLOSE_SOCK(rs);
        return false;
    }

    m_recvSocket = static_cast<uintptr_t>(rs);

    // ── Send socket ───────────────────────────────────────────────────────────
    socket_t ss = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (ss == static_cast<socket_t>(INVALID_SOCK)) {
        std::cerr << "[DiscoExportInterface] send socket() failed\n";
        CLOSE_SOCK(rs);
        m_recvSocket = static_cast<uintptr_t>(~0u);
        return false;
    }
    m_sendSocket = static_cast<uintptr_t>(ss);

    // ── Start receive thread ──────────────────────────────────────────────────
    m_running.store(true);
    m_lastPacketTime = std::chrono::steady_clock::now();
    m_thread = std::thread(&DiscoExportInterface::ReceiveThreadFunc, this);

    std::cout << "[DiscoExportInterface] Listening on port " << recvPort
              << ", sending to " << sendHost << ":" << sendPort << "\n";
    return true;
}

// =============================================================================
//  Stop
// =============================================================================

void DiscoExportInterface::Stop() {
    m_running.store(false);

    if (m_thread.joinable()) {
        m_thread.join();
    }

    if (sockValid(m_recvSocket)) {
        CLOSE_SOCK(toSock(m_recvSocket));
        m_recvSocket = static_cast<uintptr_t>(~0u);
    }
    if (sockValid(m_sendSocket)) {
        CLOSE_SOCK(toSock(m_sendSocket));
        m_sendSocket = static_cast<uintptr_t>(~0u);
    }
}

// =============================================================================
//  Public accessors
// =============================================================================

OwnshipState DiscoExportInterface::GetCurrentState() const {
    std::lock_guard<std::mutex> lk(m_stateMutex);
    return m_state;
}

float DiscoExportInterface::GetArgumentValue(int argNum) const {
    std::lock_guard<std::mutex> lk(m_argMutex);
    auto it = m_args.find(argNum);
    return (it != m_args.end()) ? it->second.lastValue : 0.0f;
}

// =============================================================================
//  Argument monitoring registration
// =============================================================================

void DiscoExportInterface::RegisterArgument(int argNum,
                                             std::string argName,
                                             ArgumentCallback cb) {
    std::lock_guard<std::mutex> lk(m_argMutex);
    ArgEntry& e = m_args[argNum];
    e.name      = std::move(argName);
    e.callback  = std::move(cb);
    // lastValue stays at -999 sentinel until first packet populates it
}

void DiscoExportInterface::UnregisterArgument(int argNum) {
    std::lock_guard<std::mutex> lk(m_argMutex);
    m_args.erase(argNum);
}

// =============================================================================
//  Connection callback registration
// =============================================================================

void DiscoExportInterface::SetConnectionCallback(ConnectionCallback cb) {
    m_connectionCallback = std::move(cb);
}

// =============================================================================
//  SendClick
// =============================================================================

bool DiscoExportInterface::SendClick(int deviceId, int cmdId, float value,
                                      const std::string& description) {
    if (!sockValid(m_sendSocket)) return false;

    char buf[96];
    int  len = std::snprintf(buf, sizeof(buf),
                             "CLICK %d %d %.4f\n", deviceId, cmdId, value);

    sockaddr_in dest{};
    dest.sin_family      = AF_INET;
    dest.sin_port        = htons(m_sendPort);
    ::inet_pton(AF_INET, m_sendHost.c_str(), &dest.sin_addr);

    bool ok = (::sendto(toSock(m_sendSocket), buf, len, 0,
                         reinterpret_cast<sockaddr*>(&dest),
                         sizeof(dest)) == len);

    // Post to debug panel (COMMAND_SENT)
    if (ok && m_queue) {
        std::string line = description.empty()
            ? std::string(buf, static_cast<size_t>(len > 0 ? len - 1 : 0))
            : description + " → " + std::string(buf, static_cast<size_t>(len > 0 ? len - 1 : 0));
        m_queue->Push(UIEvent::CommandSent(line));
    }

    return ok;
}

// =============================================================================
//  Receive thread
// =============================================================================

void DiscoExportInterface::ReceiveThreadFunc() {
    constexpr int kBufSize = 8192;
    char buf[kBufSize];

    while (m_running.load()) {
        int n = ::recv(toSock(m_recvSocket), buf, kBufSize - 1, 0);

        if (n > 0) {
            buf[n] = '\0';
            m_lastPacketTime = std::chrono::steady_clock::now();
            ParsePacket(std::string(buf, static_cast<size_t>(n)));

            if (!m_connected.load()) {
                // Connection just came up — SetConnected posts the event
                std::lock_guard<std::mutex> lk(m_stateMutex);
                SetConnected(true, m_state.aircraftType);
            }
        }

        CheckHeartbeat();
    }
}

// =============================================================================
//  CheckHeartbeat
// =============================================================================

void DiscoExportInterface::CheckHeartbeat() {
    if (!m_connected.load()) return;

    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now() - m_lastPacketTime)
                   .count();

    if (elapsed > m_heartbeatTimeoutMs) {
        SetConnected(false);
    }
}

// =============================================================================
//  SetConnected  (called on receive thread — queue-safe)
// =============================================================================

void DiscoExportInterface::SetConnected(bool connected,
                                        const std::string& aircraft) {
    bool was = m_connected.exchange(connected);
    if (was == connected) {
        // Check if aircraft name changed while already connected
        if (connected && aircraft != m_lastAircraft && !aircraft.empty()) {
            m_lastAircraft = aircraft;
            if (m_queue)
                m_queue->Push(UIEvent::DCSConnectionChange(true, aircraft));
            if (m_connectionCallback)
                m_connectionCallback(true, aircraft);
        }
        return;
    }

    if (connected) {
        m_lastAircraft = aircraft;
        std::cout << "[DiscoExportInterface] DCS connected — aircraft: "
                  << (aircraft.empty() ? "(unknown)" : aircraft) << "\n";
    } else {
        m_lastAircraft.clear();
        std::cout << "[DiscoExportInterface] DCS disconnected (heartbeat timeout)\n";
    }

    if (m_queue)
        m_queue->Push(UIEvent::DCSConnectionChange(connected, aircraft));
    if (m_connectionCallback)
        m_connectionCallback(connected, aircraft);
}

// =============================================================================
//  ParsePacket  — minimal JSON parse using nlohmann::json
// =============================================================================

void DiscoExportInterface::ParsePacket(const std::string& json) {
    try {
        auto j = nlohmann::json::parse(json, nullptr, /*exceptions=*/false);
        if (!j.is_object()) return;

        // ── Flight data ───────────────────────────────────────────────────────
        {
            std::lock_guard<std::mutex> lk(m_stateMutex);
            m_state.modelTime    = j.value("t",    0.0);
            m_state.ias_ms       = j.value("ias",  0.0f);
            m_state.tas_ms       = j.value("tas",  0.0f);
            m_state.mach         = j.value("mach", 0.0f);
            m_state.alt_msl      = j.value("alt",  0.0f);
            m_state.alt_agl      = j.value("agl",  0.0f);
            m_state.vs_ms        = j.value("vs",   0.0f);
            m_state.hdg_rad      = j.value("hdg",  0.0f);
            m_state.aoa_rad      = j.value("aoa",  0.0f);
            m_state.gx           = j.value("gx",   0.0f);
            m_state.gy           = j.value("gy",   0.0f);
            m_state.gz           = j.value("gz",   0.0f);
            m_state.fuel_int_kg  = j.value("fi",   0.0f);
            m_state.fuel_ext_kg  = j.value("fe",   0.0f);
            m_state.rpm_left     = j.value("rpmL", 0.0f);
            m_state.rpm_right    = j.value("rpmR", 0.0f);
            m_state.aircraftType = j.value("ac",   std::string{});
        }

        // ── Argument deltas ───────────────────────────────────────────────────
        if (j.contains("args") && j["args"].is_object()) {
            std::lock_guard<std::mutex> lk(m_argMutex);
            for (auto& [keyStr, val] : j["args"].items()) {
                int argNum = 0;
                try { argNum = std::stoi(keyStr); } catch (...) { continue; }
                float newVal = val.get<float>();

                auto it = m_args.find(argNum);
                if (it == m_args.end()) continue;

                float oldVal = it->second.lastValue;

                // Handle the first-ever value (sentinel -999)
                if (oldVal < -100.0f) {
                    it->second.lastValue = newVal;
                    continue;
                }

                it->second.lastValue = newVal;

                if (std::abs(newVal - oldVal) > 0.01f && it->second.callback) {
                    it->second.callback(argNum, newVal, oldVal);
                }
            }
        }

        // ── Aircraft name change detection ────────────────────────────────────
        {
            std::lock_guard<std::mutex> lk(m_stateMutex);
            const std::string& ac = m_state.aircraftType;
            if (m_connected.load() && !ac.empty() && ac != m_lastAircraft) {
                // Release state lock before calling SetConnected
                std::string acCopy = ac;
                // Unlock happens at end of scope before SetConnected
                m_lastAircraft = acCopy;   // update under lock
            }
        }

    } catch (const std::exception& e) {
        std::cerr << "[DiscoExportInterface] JSON parse error: " << e.what() << "\n";
    }
}

} // namespace disco
