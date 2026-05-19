// =============================================================================
// disco-io/src/wsa_scope.h
// Internal helper — do NOT include from public headers.
//
// Provides idempotent, thread-safe Winsock 2.2 initialisation and cleanup.
// Designed as a per-object (non-static) value member of classes that own their
// own WSA lifetime (UdpReceiver, CommandSender).
//
// Thread-safety guarantee:
//   cleanup() may be called concurrently from multiple threads (e.g. stop()
//   on the main thread and the error path in receiveLoop() on the receive
//   thread).  The atomic exchange in cleanup() guarantees WSACleanup() is
//   called exactly once regardless of how many concurrent callers race.
// =============================================================================

#pragma once

// This header pulls in winsock2 — only include it from .cpp translation units,
// never from public headers (udp_receiver.h, command_sender.h).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>

#include <atomic>
#include <iostream>

namespace disco_io {

/// RAII / idempotent guard for a single WSAStartup / WSACleanup pair.
///
/// Usage:
///   - Call init() when the socket should be created.  Safe to call multiple
///     times; only the first call actually invokes WSAStartup.
///   - Call cleanup() (or let the destructor run) to release.  Safe to call
///     from multiple threads simultaneously; WSACleanup is invoked at most once.
class WsaScope {
public:
    WsaScope()  = default;
    ~WsaScope() { cleanup(); }

    // Non-copyable, non-movable (owns WSA reference count)
    WsaScope(const WsaScope&)            = delete;
    WsaScope& operator=(const WsaScope&) = delete;

    /// Call WSAStartup(2,2).  Idempotent — no-op if already initialised.
    /// @return true on success, false if WSAStartup failed.
    bool init()
    {
        if (active_.load(std::memory_order_acquire)) return true;
        WSADATA wsaData{};
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            std::cerr << "[disco-io] WSAStartup failed\n";
            return false;
        }
        active_.store(true, std::memory_order_release);
        return true;
    }

    /// Call WSACleanup().  Guaranteed to call it at most once even when invoked
    /// concurrently from multiple threads.
    void cleanup()
    {
        if (active_.exchange(false, std::memory_order_acq_rel)) {
            WSACleanup();
        }
    }

    /// True if WSAStartup has been called and WSACleanup has not yet been called.
    bool isActive() const { return active_.load(std::memory_order_acquire); }

private:
    std::atomic<bool> active_{false};
};

} // namespace disco_io
