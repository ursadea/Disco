#pragma once
#include <string>
#include <functional>
#include <unordered_map>
#include <thread>
#include <atomic>
#include <mutex>
#include <chrono>
#include <cstdint>

#include "ui/ui_event_queue.h"

namespace disco {

// =============================================================================
//  DCSBIOSInterface — live DCS-BIOS UDP integration
//
//  Receives binary DCS-BIOS export frames from DCS World via UDP multicast
//  and writes cockpit control values back via unicast UDP.
//
//  Thread-safety:
//    • Initialize() / Shutdown() must be called from the same thread.
//    • GetIntegerValue(), GetAircraftName(), IsConnected(), SendControl() are
//      safe to call from any thread after Initialize() returns true.
//    • RegisterAddressCallback() must be called before Initialize().
//
//  Protocol (export, DCS → app):
//    Multicast 239.255.50.10 : 5010  (configurable)
//    Binary frames: [sync: 0x55 0x55 0x55 0x55] then repeating
//                   [address: uint16 LE][count: uint16 LE][count bytes of data]
//    Aircraft name: address 0x0000, first 16 bytes, null-terminated.
//
//  Protocol (import, app → DCS):
//    Unicast 127.0.0.1 : 7778  (configurable)
//    ASCII: "CONTROL_ID VALUE\n"
// =============================================================================
class DCSBIOSInterface {
public:
    explicit DCSBIOSInterface(UIEventQueue& queue);
    ~DCSBIOSInterface();

    DCSBIOSInterface(const DCSBIOSInterface&)            = delete;
    DCSBIOSInterface& operator=(const DCSBIOSInterface&) = delete;

    // ── Lifecycle ─────────────────────────────────────────────────────────────

    /// Open sockets and start the receiver thread.
    /// @param exportAddr  Multicast group address (default "239.255.50.10")
    /// @param exportPort  UDP port DCS exports to   (default 5010)
    /// @param importAddr  Unicast address to send commands to (default "127.0.0.1")
    /// @param importPort  UDP port DCS listens on   (default 7778)
    bool Initialize(const std::string& exportAddr, uint16_t exportPort,
                    const std::string& importAddr, uint16_t importPort);

    void Shutdown();

    // ── State queries (thread-safe) ───────────────────────────────────────────

    uint16_t    GetIntegerValue(uint16_t address) const;
    std::string GetAircraftName() const;
    bool        IsConnected() const { return connected_.load(); }

    // ── Control output ────────────────────────────────────────────────────────

    /// Send a DCS-BIOS control command.
    /// @param controlId  e.g. "GEAR_HANDLE"
    /// @param value      e.g. "1"
    bool SendControl(const std::string& controlId, const std::string& value);

    // ── Address-change callbacks (register before Initialize) ─────────────────

    using AddressCallback = std::function<void(uint16_t address, uint16_t data)>;
    void RegisterAddressCallback(uint16_t address, AddressCallback cb);

private:
    void ReceiverThread();
    void ProcessFrame(const uint8_t* buf, size_t len);
    void UpdateConnectionStatus(bool connected);
    void MaybeUpdateAircraftName(const uint8_t* data, uint16_t count);

    // Returns a 4-digit uppercase hex string, e.g. 0x1A2B → "1A2B"
    static std::string ToHex4(uint16_t v);

    UIEventQueue& uiQueue_;

    // Live BIOS state mirror: address → 16-bit value
    mutable std::mutex stateMutex_;
    std::unordered_map<uint16_t, uint16_t> state_;
    std::string aircraftName_;

    std::atomic<bool> connected_{ false };

    // Per-address callbacks registered before Initialize()
    std::unordered_map<uint16_t, AddressCallback> callbacks_;

    // Receiver thread lifecycle
    std::atomic<bool> running_{ false };
    std::thread       recvThread_;

    // Socket handles stored as uintptr_t to avoid exposing <winsock2.h> in this
    // header.  On Windows SOCKET == UINT_PTR; on Linux the int fits fine.
    // Sentinel value matches INVALID_SOCKET (Windows) / -1 (Linux).
#ifdef _WIN32
    uintptr_t recvSocket_{ ~uintptr_t{0} };
    uintptr_t sendSocket_{ ~uintptr_t{0} };
    bool      wsaInit_{ false };
#else
    int recvSocket_{ -1 };
    int sendSocket_{ -1 };
#endif

    std::string  importAddr_;
    uint16_t     importPort_{ 7778 };

    // Connection watchdog — we declare disconnected after kTimeoutMs with no data
    std::chrono::steady_clock::time_point lastFrameTime_;
    static constexpr auto kTimeoutMs = std::chrono::milliseconds(2000);

    // UI debug stream throttling (prevents queue blow-up under heavy BIOS traffic)
    std::chrono::steady_clock::time_point lastDebugUiPush_{};
    size_t droppedDebugLines_ = 0;
    static constexpr size_t kMaxUiDebugBacklog = 2000;
    static constexpr auto kDebugUiInterval = std::chrono::milliseconds(100);
};

} // namespace disco
