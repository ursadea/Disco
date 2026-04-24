// =============================================================================
// disco-io/src/command_sender.cpp
// =============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")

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
// Private send()
// ---------------------------------------------------------------------------

void CommandSender::send(const std::string& id, const std::string& arg)
{
    if (!initialized_) {
        std::cerr << "[disco-io] CommandSender::send called before init()\n";
        return;
    }

    std::string cmd = id + " " + arg + "\n";

    sockaddr_in dest{};
    dest.sin_family      = AF_INET;
    dest.sin_addr.s_addr = dest_addr_;
    dest.sin_port        = dest_port_;

    int result = sendto(static_cast<SOCKET>(sock_),
                        cmd.c_str(),
                        static_cast<int>(cmd.size()),
                        0,
                        reinterpret_cast<sockaddr*>(&dest),
                        sizeof(dest));

    if (result == SOCKET_ERROR) {
        std::cerr << "[disco-io] sendto() failed: " << WSAGetLastError() << "\n";
    }
}

void CommandSender::sendRaw(const std::string& msg)
{
    if (!initialized_) {
        std::cerr << "[disco-io] CommandSender::sendRaw called before init()\n";
        return;
    }

    sockaddr_in dest{};
    dest.sin_family      = AF_INET;
    dest.sin_addr.s_addr = dest_addr_;
    dest.sin_port        = dest_port_;

    int result = sendto(static_cast<SOCKET>(sock_),
                        msg.c_str(),
                        static_cast<int>(msg.size()),
                        0,
                        reinterpret_cast<sockaddr*>(&dest),
                        sizeof(dest));

    if (result == SOCKET_ERROR) {
        std::cerr << "[disco-io] sendto() failed: " << WSAGetLastError() << "\n";
    }
}

} // namespace disco_io
