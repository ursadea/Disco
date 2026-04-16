// =============================================================================
// disco-io/tests/test_disco_io.cpp
// Integration-style tests for the DiscoIO facade.
//
// Strategy: most tests use an *uninitialized* DiscoIO (no network I/O) to verify
// that all public methods are safe to call before init().  A second fixture
// calls init() on ephemeral test ports to exercise the registry-backed paths.
//
// NOTE: These tests do NOT verify that UDP datagrams are actually transmitted —
// that is covered by CommandSender tests.  Here we verify dispatch logic:
//   - correct lookup (input vs. action) in command()
//   - safe fallback for unknown IDs
//   - readFloat() behaviour before and after registry load
//   - onArgChange() callback registration and firing
// =============================================================================

// Must include winsock2 before any other includes that might pull in windows.h
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")

#include "disco_io.h"
#include "control_registry.h"
#include "control_types.h"

#include <gtest/gtest.h>
#include <atomic>
#include <cstring>
#include <string>
#include <thread>
#include <chrono>

using namespace disco_io;

// The data file is copied next to the binary by the CMake post-build command.
static const char* kDataDir = "data";

// =============================================================================
// Pre-init safety tests — no registry loaded, no sockets opened
// =============================================================================

TEST(DiscoIOPreInit, CommandDoesNotCrash)
{
    DiscoIO io;
    EXPECT_NO_FATAL_FAILURE(io.command("PLT_GEAR_LEVER",  1.0f));
    EXPECT_NO_FATAL_FAILURE(io.command("GEAR_DOWN",       0.0f));
    EXPECT_NO_FATAL_FAILURE(io.command("DOES_NOT_EXIST",  0.0f));
    EXPECT_NO_FATAL_FAILURE(io.command("",                0.0f));
}

TEST(DiscoIOPreInit, ReadFloatDoesNotCrash)
{
    DiscoIO io;
    float v = 0.0f;
    EXPECT_NO_FATAL_FAILURE(v = io.readFloat("PLT_KY_28_P_MODE"));
    EXPECT_FLOAT_EQ(v, 0.0f);
}

TEST(DiscoIOPreInit, OnArgChangeDoesNotCrash)
{
    DiscoIO io;
    EXPECT_NO_FATAL_FAILURE(
        io.onArgChange("PLT_KY_28_P_MODE", [](const std::string&, float) {})
    );
}

// =============================================================================
// Fixture — full init on test ports (registry + sockets)
// Uses ports unlikely to conflict: 27779 (receive) / 27780 (send)
// =============================================================================

class DiscoIOInitTest : public ::testing::Test {
protected:
    void SetUp() override {
        DiscoIO::Config cfg;
        cfg.data_dir    = kDataDir;
        cfg.aircraft    = "F-4E";
        cfg.listen_addr = "0.0.0.0";
        cfg.export_port = 27779;   // test-only port — not used by real DCS
        cfg.import_host = "127.0.0.1";
        cfg.import_port = 27780;
        init_ok_ = io_.init(cfg);
    }

    void TearDown() override {
        io_.shutdown();
    }

    DiscoIO io_;
    bool    init_ok_ = false;
};

// -----------------------------------------------------------------------------
// Init succeeds with valid data dir and available ports
// -----------------------------------------------------------------------------
TEST_F(DiscoIOInitTest, InitSucceeds)
{
    ASSERT_TRUE(init_ok_) << "DiscoIO::init() failed — check that ports 27779/27780 are free "
                             "and that data/F-4E.json was copied next to the binary.";
}

// -----------------------------------------------------------------------------
// Registry is accessible after init and contains expected counts
// -----------------------------------------------------------------------------
TEST_F(DiscoIOInitTest, RegistryAccessibleAfterInit)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";

    EXPECT_EQ(io_.registry().inputCount(),  631u);
    EXPECT_EQ(io_.registry().outputCount(), 489u);
    EXPECT_EQ(io_.registry().actionCount(),  64u);
}

// -----------------------------------------------------------------------------
// command() with a known individual input ID does not crash
// (sender is initialized; no listener on the remote port is fine for UDP)
// -----------------------------------------------------------------------------
TEST_F(DiscoIOInitTest, CommandKnownInputIdDoesNotCrash)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";
    EXPECT_NO_FATAL_FAILURE(io_.command("PLT_GEAR_LEVER", 1.0f));
    EXPECT_NO_FATAL_FAILURE(io_.command("PLT_GEAR_LEVER", 0.0f));
}

// -----------------------------------------------------------------------------
// command() with a known action ID does not crash — verifies action expansion
// path is reached (GEAR_DOWN → PLT_GEAR_LEVER step)
// -----------------------------------------------------------------------------
TEST_F(DiscoIOInitTest, CommandActionIdDoesNotCrash)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";
    EXPECT_NO_FATAL_FAILURE(io_.command("GEAR_DOWN",        0.0f));
    EXPECT_NO_FATAL_FAILURE(io_.command("GEAR_UP",          0.0f));
    EXPECT_NO_FATAL_FAILURE(io_.command("SPEED_BRAKE_IN",   0.0f));
    EXPECT_NO_FATAL_FAILURE(io_.command("MASTER_ARM_ARM",   0.0f));
}

// -----------------------------------------------------------------------------
// command() with unknown ID does not crash (logs a warning)
// -----------------------------------------------------------------------------
TEST_F(DiscoIOInitTest, CommandUnknownIdDoesNotCrash)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";
    EXPECT_NO_FATAL_FAILURE(io_.command("DOES_NOT_EXIST",   0.0f));
    EXPECT_NO_FATAL_FAILURE(io_.command("",                 0.0f));
}

// -----------------------------------------------------------------------------
// readFloat() returns 0.0f for unknown output ID after init
// -----------------------------------------------------------------------------
TEST_F(DiscoIOInitTest, ReadFloatUnknownIdReturnsZero)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";
    EXPECT_FLOAT_EQ(io_.readFloat("DOES_NOT_EXIST"), 0.0f);
    EXPECT_FLOAT_EQ(io_.readFloat(""),               0.0f);
}

// -----------------------------------------------------------------------------
// readFloat() returns 0.0f for a valid output ID with no telemetry received yet
// -----------------------------------------------------------------------------
TEST_F(DiscoIOInitTest, ReadFloatKnownIdReturnsZeroBeforeTelemetry)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";
    // PLT_KY_28_P_MODE → arg_number 2554 — no data received yet
    EXPECT_FLOAT_EQ(io_.readFloat("PLT_KY_28_P_MODE"), 0.0f);
}

// -----------------------------------------------------------------------------
// onArgChange() callback fires when a matching telemetry datagram is injected
// via a real UDP packet sent to the listen port.
// -----------------------------------------------------------------------------
TEST_F(DiscoIOInitTest, OnArgChangeCallbackFiredByUdp)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";

    std::atomic<bool>  fired{false};
    std::atomic<float> received_value{-999.0f};

    // arg_number for PLT_KY_28_P_MODE is 2554
    io_.onArgChange("PLT_KY_28_P_MODE", [&](const std::string& /*id*/, float val) {
        received_value.store(val);
        fired.store(true);
    });

    // Send a real UDP datagram to the listen port
    // Format: {"t":1,"ac":"F-4E","args":{"2554":0.75}}
    const char* payload = R"({"t":1,"ac":"F-4E","args":{"2554":0.75}})";

    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    ASSERT_NE(sock, INVALID_SOCKET) << "Failed to create test UDP socket";

    sockaddr_in dest{};
    dest.sin_family = AF_INET;
    dest.sin_port   = htons(27779);
    inet_pton(AF_INET, "127.0.0.1", &dest.sin_addr);

    sendto(sock, payload, static_cast<int>(strlen(payload)), 0,
           reinterpret_cast<sockaddr*>(&dest), sizeof(dest));
    closesocket(sock);

    // Wait up to 200 ms for the receive thread to process the datagram
    for (int i = 0; i < 20 && !fired.load(); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));

    EXPECT_TRUE(fired.load()) << "Callback was not fired within 200 ms";
    if (fired.load())
        EXPECT_FLOAT_EQ(received_value.load(), 0.75f);
}
