// =============================================================================
// disco-io/tests/test_command_sender.cpp
// Wire-format tests for CommandSender using a local loopback UDP capture socket.
// =============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")

#include "command_sender.h"

#include <gtest/gtest.h>
#include <array>
#include <chrono>
#include <string>

using namespace disco_io;

namespace {

class WsaSession {
public:
    WsaSession()
    {
        WSADATA data{};
        ok_ = (WSAStartup(MAKEWORD(2, 2), &data) == 0);
    }

    ~WsaSession()
    {
        if (ok_) {
            WSACleanup();
        }
    }

    bool ok() const { return ok_; }

private:
    bool ok_ = false;
};

class UdpCaptureSocket {
public:
    bool initLoopback()
    {
        sock_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (sock_ == INVALID_SOCKET) {
            return false;
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(0);

        if (bind(sock_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
            closesocket(sock_);
            sock_ = INVALID_SOCKET;
            return false;
        }

        sockaddr_in bound{};
        int bound_len = sizeof(bound);
        if (getsockname(sock_, reinterpret_cast<sockaddr*>(&bound), &bound_len) == SOCKET_ERROR) {
            closesocket(sock_);
            sock_ = INVALID_SOCKET;
            return false;
        }

        port_ = ntohs(bound.sin_port);
        return true;
    }

    ~UdpCaptureSocket()
    {
        if (sock_ != INVALID_SOCKET) {
            closesocket(sock_);
        }
    }

    uint16_t port() const { return port_; }

    bool receive(std::string& out_msg, int timeout_ms = 500)
    {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(sock_, &readfds);

        timeval tv{};
        tv.tv_sec = timeout_ms / 1000;
        tv.tv_usec = (timeout_ms % 1000) * 1000;

        int ready = select(0, &readfds, nullptr, nullptr, &tv);
        if (ready <= 0) {
            return false;
        }

        std::array<char, 256> buf{};
        sockaddr_in from{};
        int from_len = sizeof(from);
        int recv_len = recvfrom(sock_, buf.data(), static_cast<int>(buf.size()), 0,
                                reinterpret_cast<sockaddr*>(&from), &from_len);
        if (recv_len <= 0) {
            return false;
        }

        out_msg.assign(buf.data(), static_cast<size_t>(recv_len));
        return true;
    }

private:
    SOCKET sock_ = INVALID_SOCKET;
    uint16_t port_ = 0;
};

} // anonymous namespace

TEST(CommandSender, SetStateSendsExpectedPayload)
{
    WsaSession wsa;
    ASSERT_TRUE(wsa.ok());

    UdpCaptureSocket cap;
    ASSERT_TRUE(cap.initLoopback());

    CommandSender s;
    ASSERT_TRUE(s.init("127.0.0.1", cap.port()));
    s.setState("MASTER_ARM_SW", 1);

    std::string msg;
    ASSERT_TRUE(cap.receive(msg));
    EXPECT_EQ(msg, "MASTER_ARM_SW 1\n");
    s.shutdown();
}

TEST(CommandSender, FixedStepSendsExpectedPayload)
{
    WsaSession wsa;
    ASSERT_TRUE(wsa.ok());

    UdpCaptureSocket cap;
    ASSERT_TRUE(cap.initLoopback());

    CommandSender s;
    ASSERT_TRUE(s.init("127.0.0.1", cap.port()));
    s.fixedStep("HUD_MODE", true);

    std::string msg;
    ASSERT_TRUE(cap.receive(msg));
    EXPECT_EQ(msg, "HUD_MODE INC\n");
    s.shutdown();
}

TEST(CommandSender, VariableStepSendsExpectedPayload)
{
    WsaSession wsa;
    ASSERT_TRUE(wsa.ok());

    UdpCaptureSocket cap;
    ASSERT_TRUE(cap.initLoopback());

    CommandSender s;
    ASSERT_TRUE(s.init("127.0.0.1", cap.port()));
    s.variableStep("SOME_KNOB", -3200);

    std::string msg;
    ASSERT_TRUE(cap.receive(msg));
    EXPECT_EQ(msg, "SOME_KNOB -3200\n");
    s.shutdown();
}

TEST(CommandSender, ActionSendsExpectedPayload)
{
    WsaSession wsa;
    ASSERT_TRUE(wsa.ok());

    UdpCaptureSocket cap;
    ASSERT_TRUE(cap.initLoopback());

    CommandSender s;
    ASSERT_TRUE(s.init("127.0.0.1", cap.port()));
    s.action("SOME_BTN", "TOGGLE");

    std::string msg;
    ASSERT_TRUE(cap.receive(msg));
    EXPECT_EQ(msg, "SOME_BTN TOGGLE\n");
    s.shutdown();
}

TEST(CommandSender, ClickDeviceSendsExpectedPayload)
{
    WsaSession wsa;
    ASSERT_TRUE(wsa.ok());

    UdpCaptureSocket cap;
    ASSERT_TRUE(cap.initLoopback());

    CommandSender s;
    ASSERT_TRUE(s.init("127.0.0.1", cap.port()));
    s.clickDevice(2, 3001, 0.5f);

    std::string msg;
    ASSERT_TRUE(cap.receive(msg));
    EXPECT_EQ(msg, "CLICK 2 3001 0.5\n");
    s.shutdown();
}

TEST(CommandSender, SendRawSendsExpectedPayload)
{
    WsaSession wsa;
    ASSERT_TRUE(wsa.ok());

    UdpCaptureSocket cap;
    ASSERT_TRUE(cap.initLoopback());

    CommandSender s;
    ASSERT_TRUE(s.init("127.0.0.1", cap.port()));
    s.sendRaw("INDICATOR_SCAN\n");

    std::string msg;
    ASSERT_TRUE(cap.receive(msg));
    EXPECT_EQ(msg, "INDICATOR_SCAN\n");
    s.shutdown();
}

TEST(CommandSender, InitFailsForInvalidHost)
{
    CommandSender s;
    EXPECT_FALSE(s.init("not-an-ip", 7780));
}

TEST(CommandSender, UninitialisedSenderDoesNotCrash)
{
    CommandSender s;
    // These should log an error and return silently — never throw or crash
    EXPECT_NO_FATAL_FAILURE(s.setState("X", 1));
    EXPECT_NO_FATAL_FAILURE(s.fixedStep("X", true));
    EXPECT_NO_FATAL_FAILURE(s.variableStep("X", 100));
    EXPECT_NO_FATAL_FAILURE(s.action("X", "TOGGLE"));
}
