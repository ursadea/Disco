// =============================================================================
// disco-io/src/command_sender.cpp
// =============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")

// Internal helper — idempotent WSA lifecycle (see wsa_scope.h).
// Included here for documentation; CommandSender uses initialized_ directly.
#include "wsa_scope.h"

#include "command_sender.h"

#include <cstdio>
#include <iostream>
#include <string>

namespace disco_io {

// ---------------------------------------------------------------------------
// Destructor
// ---------------------------------------------------------------------------

CommandSender::~CommandSender()
{
    shutdown();
}

// ---------------------------------------------------------------------------
// init()
// ---------------------------------------------------------------------------

bool CommandSender::init(const std::string& host, uint16_t port)
{
    // HIGH-4 fix: guard against double-init (would call WSAStartup twice).
    if (initialized_) return true;

    WSADATA wsaData{};
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "[disco-io] CommandSender: WSAStartup failed\n";
        return false;
    }

    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) {
        std::cerr << "[disco-io] CommandSender: socket() failed: "
                  << WSAGetLastError() << "\n";
        WSACleanup();
        return false;
    }

    // Store destination for use in send()
    in_addr parsed_addr{};
    int pton_result = inet_pton(AF_INET, host.c_str(), &parsed_addr);
    if (pton_result != 1) {
        std::cerr << "[disco-io] CommandSender: invalid destination IPv4 address '"
                  << host << "'\n";
        closesocket(s);
        WSACleanup();
        return false;
    }

    dest_addr_ = parsed_addr.s_addr;
    dest_port_ = htons(port);

    sock_        = static_cast<uintptr_t>(s);
    initialized_ = true;
    return true;
}

// ---------------------------------------------------------------------------
// shutdown()
// ---------------------------------------------------------------------------

void CommandSender::shutdown()
{
    if (!initialized_) return;

    if (sock_ != ~static_cast<uintptr_t>(0)) {
        closesocket(static_cast<SOCKET>(sock_));
        sock_ = ~static_cast<uintptr_t>(0);
    }

    WSACleanup();
    initialized_ = false;
}

// ---------------------------------------------------------------------------
// Command helpers
// ---------------------------------------------------------------------------

void CommandSender::setState(const std::string& id, int value)
{
    send(id, std::to_string(value));
}

void CommandSender::fixedStep(const std::string& id, bool increment)
{
    send(id, increment ? "INC" : "DEC");
}

void CommandSender::variableStep(const std::string& id, int delta)
{
    std::string arg;
    if (delta >= 0) {
        arg = "+" + std::to_string(delta);
    } else {
        arg = std::to_string(delta); // to_string() already prepends '-'
    }
    send(id, arg);
}

void CommandSender::action(const std::string& id, const std::string& arg)
{
    send(id, arg);
}

void CommandSender::clickDevice(int device_id, int command_id, float value)
{
    // Format: "CLICK <device_id> <command_id> <value>\n"
    // value is sent with enough precision for normalised floats (0.0 – 1.0)
    char buf[128];
    std::snprintf(buf, sizeof(buf), "CLICK %d %d %.6g\n", device_id, command_id, value);
    sendRaw(buf);
}

// ---------------------------------------------------------------------------
// Private sendto helper — shared by send() and sendRaw()
// ---------------------------------------------------------------------------

bool CommandSender::sendTo(const void* data, size_t size)
{
    // HIGH-6 fix: bounds check — reject oversized messages before cast to int.
    // Prevents UB from silent truncation when msg.size() > INT_MAX.
    if (size > static_cast<size_t>(INT_MAX)) {
        std::cerr << "[disco-io] CommandSender message too large: " << size << " bytes\n";
        return false;
    }

    sockaddr_in dest{};
    dest.sin_family      = AF_INET;
    dest.sin_addr.s_addr = dest_addr_;
    dest.sin_port        = dest_port_;

    int result = sendto(static_cast<SOCKET>(sock_),
                        static_cast<const char*>(data),
                        static_cast<int>(size),
                        0,
                        reinterpret_cast<sockaddr*>(&dest),
                        sizeof(dest));

    if (result == SOCKET_ERROR) {
        std::cerr << "[disco-io] sendto() failed: " << WSAGetLastError() << "\n";
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Private send()
// ---------------------------------------------------------------------------

void CommandSender::send(const std::string& id, const std::string& arg)
{
    if (!initialized_) {
        std::cerr << "[disco-io] CommandSender::send called before init()\n";
        return;
    }

    std::string cmd = id + " " + arg + "\n";
    sendTo(cmd.c_str(), cmd.size());
}

void CommandSender::sendRaw(const std::string& msg)
{
    if (!initialized_) {
        std::cerr << "[disco-io] CommandSender::sendRaw called before init()\n";
        return;
    }

    sendTo(msg.c_str(), msg.size());
}

} // namespace disco_io
