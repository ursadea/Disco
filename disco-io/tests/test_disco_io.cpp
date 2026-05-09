// =============================================================================
// disco-io/tests/test_disco_io.cpp
// Integration-style tests for the DiscoIO facade.
//
// Strategy: most tests use an *uninitialized* DiscoIO (no network I/O) to verify
// that all public methods are safe to call before init().  A second fixture
// calls init() on ephemeral test ports to exercise the registry-backed paths.
//
// UDP-injection tests send a real datagram to the listen port and wait up to
// 200 ms for the receive thread to fire the appropriate callback.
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

TEST(DiscoIOPreInit, StateGettersReturnDefaultsBeforeInit)
{
    DiscoIO io;
    FlightState   fs = io.flightState();
    NavState      ns = io.navState();
    EngineState   es = io.engineState();
    MechState     ms = io.mechState();
    WeaponsState  ws = io.weaponsState();
    WarningsState wa = io.warningsState();
    PositionState ps = io.positionState();
    ContactsState cs = io.contactsState();
    RwrState      rs = io.rwrState();

    EXPECT_FLOAT_EQ(fs.ias,  0.0f);
    EXPECT_FLOAT_EQ(fs.alt,  0.0f);
    EXPECT_FLOAT_EQ(fs.pitch,0.0f);
    EXPECT_FLOAT_EQ(ns.hsi_hdg, 0.0f);
    EXPECT_TRUE(ns.mode.empty());
    EXPECT_FLOAT_EQ(es.rpm_l, 0.0f);
    EXPECT_FLOAT_EQ(ms.gear,  0.0f);
    EXPECT_EQ(ws.cannon, 0);
    EXPECT_FALSE(wa.master_warn);
    EXPECT_FLOAT_EQ(ps.lat, 0.0f);
    EXPECT_TRUE(cs.contacts.empty());
    EXPECT_EQ(rs.bearing, -1);
}

// =============================================================================
// Fixture — full init on test ports (registry + sockets)
// Uses ports unlikely to conflict: 27779 (receive) / 27780 (send)
// =============================================================================

class DiscoIOInitTest : public ::testing::Test {
protected:
    static uint16_t reserveEphemeralPort()
    {
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
            return 0;
        }

        SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (s == INVALID_SOCKET) {
            WSACleanup();
            return 0;
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(0);

        if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
            closesocket(s);
            WSACleanup();
            return 0;
        }

        sockaddr_in bound{};
        int bound_len = sizeof(bound);
        if (getsockname(s, reinterpret_cast<sockaddr*>(&bound), &bound_len) == SOCKET_ERROR) {
            closesocket(s);
            WSACleanup();
            return 0;
        }

        const uint16_t port = ntohs(bound.sin_port);
        closesocket(s);
        WSACleanup();
        return port;
    }

    void SetUp() override {
        export_port_ = reserveEphemeralPort();
        import_port_ = reserveEphemeralPort();

        if (export_port_ == 0 || import_port_ == 0) {
            init_ok_ = false;
            return;
        }

        DiscoIO::Config cfg;
        cfg.data_dir    = kDataDir;
        cfg.aircraft    = "F-4E";
        cfg.listen_addr = "0.0.0.0";
        cfg.export_port = export_port_;
        cfg.import_host = "127.0.0.1";
        cfg.import_port = import_port_;
        init_ok_ = io_.init(cfg);
    }

    void TearDown() override {
        io_.shutdown();
    }

    // Send a UDP datagram to the listen port and wait for a predicate to become
    // true (up to 200 ms). Returns true if predicate fired within the window.
    bool injectAndWait(const std::string& payload,
                       const std::function<bool()>& predicate,
                       int timeout_ms = 200)
    {
        SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (sock == INVALID_SOCKET) return false;

        sockaddr_in dest{};
        dest.sin_family = AF_INET;
        dest.sin_port   = htons(export_port_);
        inet_pton(AF_INET, "127.0.0.1", &dest.sin_addr);
        sendto(sock, payload.c_str(), static_cast<int>(payload.size()), 0,
               reinterpret_cast<sockaddr*>(&dest), sizeof(dest));
        closesocket(sock);

        const int step_ms = 10;
        for (int waited = 0; waited < timeout_ms; waited += step_ms) {
            if (predicate()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(step_ms));
        }
        return predicate();
    }

    DiscoIO io_;
    bool    init_ok_ = false;
    uint16_t export_port_ = 0;
    uint16_t import_port_ = 0;
};

// -----------------------------------------------------------------------------
// Init succeeds with valid data dir and available ports
// -----------------------------------------------------------------------------
TEST_F(DiscoIOInitTest, InitSucceeds)
{
    ASSERT_TRUE(init_ok_) << "DiscoIO::init() failed — check that dynamic test ports are available "
                             "and that data/F-4E.json was copied next to the binary.";
}

// -----------------------------------------------------------------------------
// Registry is accessible after init and contains expected counts
// -----------------------------------------------------------------------------
TEST_F(DiscoIOInitTest, RegistryAccessibleAfterInit)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";

    EXPECT_EQ(io_.registry().inputCount(),  633u);
    EXPECT_EQ(io_.registry().outputCount(), 489u);
    EXPECT_EQ(io_.registry().actionCount(),  100u);
}

// -----------------------------------------------------------------------------
// command() with a known individual input ID does not crash
// -----------------------------------------------------------------------------
TEST_F(DiscoIOInitTest, CommandKnownInputIdDoesNotCrash)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";
    EXPECT_NO_FATAL_FAILURE(io_.command("PLT_GEAR_LEVER", 1.0f));
    EXPECT_NO_FATAL_FAILURE(io_.command("PLT_GEAR_LEVER", 0.0f));
}

// -----------------------------------------------------------------------------
// command() with a known action ID does not crash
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

    const char* payload = R"({"t":1,"ac":"F-4E","args":{"2554":0.75}})";
    bool ok = injectAndWait(payload, [&]{ return fired.load(); });

    EXPECT_TRUE(ok) << "Callback was not fired within 200 ms";
    if (fired.load())
        EXPECT_FLOAT_EQ(received_value.load(), 0.75f);
}

// =============================================================================
// FlightState — parse all 22 fields via UDP injection
// =============================================================================

TEST_F(DiscoIOInitTest, FlightCallbackFiredByUdp)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";

    std::atomic<bool> fired{false};
    FlightState received{};

    io_.onFlightUpdate([&](const FlightState& s) {
        received = s;
        fired.store(true);
    });

    const std::string payload = R"({
        "t":1,"ac":"F-4E",
        "flight":{
            "ias":100.5,"tas":110.2,"mach":0.33,
            "alt":3000.0,"agl":2900.0,"vs":-1.5,
            "hdg":1.57,"aoa":0.05,
            "pitch":0.1,"bank":-0.2,"yaw":0.3,
            "sideslip":0.01,"slip_ball":0.5,
            "gx":0.1,"gy":1.0,"gz":0.0,
            "vx":50.0,"vy":1.0,"vz":-2.0,
            "wx":5.0,"wy":0.0,"wz":1.0
        }
    })";

    bool ok = injectAndWait(payload, [&]{ return fired.load(); });

    ASSERT_TRUE(ok) << "FlightState callback not fired within 200 ms";
    EXPECT_FLOAT_EQ(received.ias,       100.5f);
    EXPECT_FLOAT_EQ(received.tas,       110.2f);
    EXPECT_FLOAT_EQ(received.mach,      0.33f);
    EXPECT_FLOAT_EQ(received.alt,       3000.0f);
    EXPECT_FLOAT_EQ(received.agl,       2900.0f);
    EXPECT_FLOAT_EQ(received.vs,        -1.5f);
    EXPECT_FLOAT_EQ(received.hdg,       1.57f);
    EXPECT_FLOAT_EQ(received.aoa,       0.05f);
    EXPECT_FLOAT_EQ(received.pitch,     0.1f);
    EXPECT_FLOAT_EQ(received.bank,      -0.2f);
    EXPECT_FLOAT_EQ(received.yaw,       0.3f);
    EXPECT_FLOAT_EQ(received.sideslip,  0.01f);
    EXPECT_FLOAT_EQ(received.slip_ball, 0.5f);
    EXPECT_FLOAT_EQ(received.gx,        0.1f);
    EXPECT_FLOAT_EQ(received.gy,        1.0f);
    EXPECT_FLOAT_EQ(received.gz,        0.0f);
    EXPECT_FLOAT_EQ(received.vx,        50.0f);
    EXPECT_FLOAT_EQ(received.vy,        1.0f);
    EXPECT_FLOAT_EQ(received.vz,        -2.0f);
    EXPECT_FLOAT_EQ(received.wx,        5.0f);
    EXPECT_FLOAT_EQ(received.wy,        0.0f);
    EXPECT_FLOAT_EQ(received.wz,        1.0f);
}

TEST_F(DiscoIOInitTest, FlightCallbackNotFiredWhenUnchanged)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";

    std::atomic<int> fire_count{0};
    io_.onFlightUpdate([&](const FlightState&) { fire_count.fetch_add(1); });

    // Send same payload twice — second should not fire
    const std::string payload = R"({"t":1,"ac":"F-4E","flight":{"ias":55.0,"tas":55.0,"mach":0.08,"alt":500.0,"agl":500.0,"vs":0.0,"hdg":0.0,"aoa":0.0,"pitch":0.0,"bank":0.0,"yaw":0.0,"sideslip":0.0,"slip_ball":0.0,"gx":0.0,"gy":1.0,"gz":0.0,"vx":0.0,"vy":0.0,"vz":0.0,"wx":0.0,"wy":0.0,"wz":0.0}})";

    injectAndWait(payload, [&]{ return fire_count.load() >= 1; });
    int after_first = fire_count.load();
    injectAndWait(payload, [&]{ return false; }, 50);  // wait 50 ms for any spurious fire

    EXPECT_EQ(after_first, 1);
    EXPECT_EQ(fire_count.load(), 1) << "Callback fired a second time for identical data";
}

// =============================================================================
// NavState — parse all 14 fields via UDP injection
// =============================================================================

TEST_F(DiscoIOInitTest, NavCallbackFiredByUdp)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";

    std::atomic<bool> fired{false};
    NavState received{};

    io_.onNavUpdate([&](const NavState& s) {
        received = s;
        fired.store(true);
    });

    const std::string payload = R"({
        "t":1,"ac":"F-4E",
        "nav":{
            "hsi_hdg":1.5,"hsi_course":0.8,"hsi_bearing":2.1,"hsi_dev":0.05,
            "glide_dev":0.1,"side_dev":-0.2,
            "radar_alt":500.0,"baro_mmhg":760.0,
            "mode":"TACAN","submode":"","acs":"NAV",
            "wp_num":3,"wp_speed":200.0,"wp_action":"Turning"
        }
    })";

    bool ok = injectAndWait(payload, [&]{ return fired.load(); });

    ASSERT_TRUE(ok) << "NavState callback not fired within 200 ms";
    EXPECT_FLOAT_EQ(received.hsi_hdg,     1.5f);
    EXPECT_FLOAT_EQ(received.hsi_course,  0.8f);
    EXPECT_FLOAT_EQ(received.hsi_bearing, 2.1f);
    EXPECT_FLOAT_EQ(received.hsi_dev,     0.05f);
    EXPECT_FLOAT_EQ(received.glide_dev,   0.1f);
    EXPECT_FLOAT_EQ(received.side_dev,    -0.2f);
    EXPECT_FLOAT_EQ(received.radar_alt,   500.0f);
    EXPECT_FLOAT_EQ(received.baro_mmhg,   760.0f);
    EXPECT_EQ(received.mode,              "TACAN");
    EXPECT_EQ(received.submode,           "");
    EXPECT_EQ(received.acs,               "NAV");
    EXPECT_EQ(received.wp_num,            3);
    EXPECT_FLOAT_EQ(received.wp_speed,    200.0f);
    EXPECT_EQ(received.wp_action,         "Turning");
}

// =============================================================================
// EngineState — parse all 10 fields via UDP injection
// =============================================================================

TEST_F(DiscoIOInitTest, EngineCallbackFiredByUdp)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";

    std::atomic<bool> fired{false};
    EngineState received{};

    io_.onEngineUpdate([&](const EngineState& s) {
        received = s;
        fired.store(true);
    });

    const std::string payload = R"({
        "t":1,"ac":"F-4E",
        "engine":{
            "rpm_l":82.5,"rpm_r":83.0,
            "temp_l":650.0,"temp_r":645.0,
            "fuel_flow_l":0.85,"fuel_flow_r":0.87,
            "hyd_l":207.0,"hyd_r":207.0,
            "fuel_int":4200.0,"fuel_ext":1200.0
        }
    })";

    bool ok = injectAndWait(payload, [&]{ return fired.load(); });

    ASSERT_TRUE(ok) << "EngineState callback not fired within 200 ms";
    EXPECT_FLOAT_EQ(received.rpm_l,       82.5f);
    EXPECT_FLOAT_EQ(received.rpm_r,       83.0f);
    EXPECT_FLOAT_EQ(received.temp_l,      650.0f);
    EXPECT_FLOAT_EQ(received.temp_r,      645.0f);
    EXPECT_FLOAT_EQ(received.fuel_flow_l, 0.85f);
    EXPECT_FLOAT_EQ(received.fuel_flow_r, 0.87f);
    EXPECT_FLOAT_EQ(received.hyd_l,       207.0f);
    EXPECT_FLOAT_EQ(received.hyd_r,       207.0f);
    EXPECT_FLOAT_EQ(received.fuel_int,    4200.0f);
    EXPECT_FLOAT_EQ(received.fuel_ext,    1200.0f);
}

// =============================================================================
// MechState — parse all 10 fields via UDP injection
// =============================================================================

TEST_F(DiscoIOInitTest, MechCallbackFiredByUdp)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";

    std::atomic<bool> fired{false};
    MechState received{};

    io_.onMechUpdate([&](const MechState& s) {
        received = s;
        fired.store(true);
    });

    const std::string payload = R"({
        "t":1,"ac":"F-4E",
        "mech":{
            "gear":1.0,"flaps":0.5,"speedbrake":0.3,
            "hook":0.0,"canopy":0.0,
            "elev_l":-0.1,"elev_r":-0.1,
            "ail_l":0.05,"ail_r":-0.05,"rudder":0.02
        }
    })";

    bool ok = injectAndWait(payload, [&]{ return fired.load(); });

    ASSERT_TRUE(ok) << "MechState callback not fired within 200 ms";
    EXPECT_FLOAT_EQ(received.gear,       1.0f);
    EXPECT_FLOAT_EQ(received.flaps,      0.5f);
    EXPECT_FLOAT_EQ(received.speedbrake, 0.3f);
    EXPECT_FLOAT_EQ(received.hook,       0.0f);
    EXPECT_FLOAT_EQ(received.canopy,     0.0f);
    EXPECT_FLOAT_EQ(received.elev_l,     -0.1f);
    EXPECT_FLOAT_EQ(received.elev_r,     -0.1f);
    EXPECT_FLOAT_EQ(received.ail_l,      0.05f);
    EXPECT_FLOAT_EQ(received.ail_r,      -0.05f);
    EXPECT_FLOAT_EQ(received.rudder,     0.02f);
}

// =============================================================================
// WeaponsState — parse all 4 fields via UDP injection
// =============================================================================

TEST_F(DiscoIOInitTest, WeaponsCallbackFiredByUdp)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";

    std::atomic<bool> fired{false};
    WeaponsState received{};

    io_.onWeaponsUpdate([&](const WeaponsState& s) {
        received = s;
        fired.store(true);
    });

    const std::string payload = R"({
        "t":1,"ac":"F-4E",
        "weapons":{"station":3,"cannon":639,"chaff":60,"flare":30}
    })";

    bool ok = injectAndWait(payload, [&]{ return fired.load(); });

    ASSERT_TRUE(ok) << "WeaponsState callback not fired within 200 ms";
    EXPECT_EQ(received.station, 3);
    EXPECT_EQ(received.cannon,  639);
    EXPECT_EQ(received.chaff,   60);
    EXPECT_EQ(received.flare,   30);
}

// =============================================================================
// WarningsState — parse all 8 fields via UDP injection
// =============================================================================

TEST_F(DiscoIOInitTest, WarningsCallbackFiredByUdp)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";

    std::atomic<bool> fired{false};
    WarningsState received{};

    io_.onWarningsUpdate([&](const WarningsState& s) {
        received = s;
        fired.store(true);
    });

    const std::string payload = R"({
        "t":1,"ac":"F-4E",
        "warnings":{
            "master_warn":true,"ap_on":false,
            "canopy_open":true,"stall":false,
            "gear_fail":false,"radar_fail":false,
            "eng_l_fail":false,"eng_r_fail":false
        }
    })";

    bool ok = injectAndWait(payload, [&]{ return fired.load(); });

    ASSERT_TRUE(ok) << "WarningsState callback not fired within 200 ms";
    EXPECT_TRUE(received.master_warn);
    EXPECT_FALSE(received.ap_on);
    EXPECT_TRUE(received.canopy_open);
    EXPECT_FALSE(received.stall);
    EXPECT_FALSE(received.gear_fail);
    EXPECT_FALSE(received.radar_fail);
    EXPECT_FALSE(received.eng_l_fail);
    EXPECT_FALSE(received.eng_r_fail);
}

TEST_F(DiscoIOInitTest, WarningsCallbackNotFiredWhenUnchanged)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";

    std::atomic<int> fire_count{0};
    io_.onWarningsUpdate([&](const WarningsState&) { fire_count.fetch_add(1); });

    const std::string payload = R"({"t":1,"ac":"F-4E","warnings":{"master_warn":false,"ap_on":false,"canopy_open":false,"stall":false,"gear_fail":false,"radar_fail":false,"eng_l_fail":false,"eng_r_fail":false}})";

    injectAndWait(payload, [&]{ return fire_count.load() >= 1; });
    int after_first = fire_count.load();
    injectAndWait(payload, [&]{ return false; }, 50);

    EXPECT_EQ(after_first, 1);
    EXPECT_EQ(fire_count.load(), 1) << "Callback fired twice for identical warnings data";
}

// =============================================================================
// PositionState — parse all 6 fields via UDP injection
// =============================================================================

TEST_F(DiscoIOInitTest, PositionCallbackFiredByUdp)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";

    std::atomic<bool> fired{false};
    PositionState received{};

    io_.onPositionUpdate([&](const PositionState& s) {
        received = s;
        fired.store(true);
    });

    const std::string payload = R"({
        "t":1,"ac":"F-4E",
        "position":{
            "lat":36.1234,"lon":-115.9876,
            "unit":"Dodge 1-1","group":"Dodge",
            "coalition":2,"radar_on":true
        }
    })";

    bool ok = injectAndWait(payload, [&]{ return fired.load(); });

    ASSERT_TRUE(ok) << "PositionState callback not fired within 200 ms";
    EXPECT_FLOAT_EQ(received.lat,       36.1234f);
    EXPECT_FLOAT_EQ(received.lon,       -115.9876f);
    EXPECT_EQ(received.unit,            "Dodge 1-1");
    EXPECT_EQ(received.group,           "Dodge");
    EXPECT_EQ(received.coalition,       2);
    EXPECT_TRUE(received.radar_on);
}

// =============================================================================
// ContactsState — parse contact array via UDP injection
// =============================================================================

TEST_F(DiscoIOInitTest, ContactsCallbackFiredByUdp)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";

    std::atomic<bool> fired{false};
    ContactsState received{};

    io_.onContactsUpdate([&](const ContactsState& s) {
        received = s;
        fired.store(true);
    });

    const std::string payload = R"({
        "t":1,"ac":"F-4E",
        "contacts":[
            {"id":1001,"name":"Bandit 1","coal":1,"hdg":3.14,"alt":5000.0,"lat":36.2,"lon":-116.0,"dist":18520.0},
            {"id":1002,"name":"Bandit 2","coal":1,"hdg":2.80,"alt":4800.0,"lat":36.3,"lon":-116.1,"dist":25000.0}
        ]
    })";

    bool ok = injectAndWait(payload, [&]{ return fired.load(); });

    ASSERT_TRUE(ok) << "ContactsState callback not fired within 200 ms";
    ASSERT_EQ(received.contacts.size(), 2u);

    EXPECT_EQ(received.contacts[0].id,        1001);
    EXPECT_EQ(received.contacts[0].name,      "Bandit 1");
    EXPECT_EQ(received.contacts[0].coalition, 1);
    EXPECT_FLOAT_EQ(received.contacts[0].hdg, 3.14f);
    EXPECT_FLOAT_EQ(received.contacts[0].alt, 5000.0f);
    EXPECT_FLOAT_EQ(received.contacts[0].lat, 36.2f);
    EXPECT_FLOAT_EQ(received.contacts[0].lon, -116.0f);
    EXPECT_FLOAT_EQ(received.contacts[0].dist,18520.0f);

    EXPECT_EQ(received.contacts[1].id,        1002);
    EXPECT_EQ(received.contacts[1].name,      "Bandit 2");
}

TEST_F(DiscoIOInitTest, ContactsEmptyArrayFiresCallback)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";

    std::atomic<bool> fired{false};
    ContactsState received{};
    received.contacts.push_back({});  // seed with non-empty so we can detect change

    io_.onContactsUpdate([&](const ContactsState& s) {
        received = s;
        fired.store(true);
    });

    // Empty array — still fires (always fires on contacts section presence)
    const std::string payload = R"({"t":1,"ac":"F-4E","contacts":[]})";
    bool ok = injectAndWait(payload, [&]{ return fired.load(); });

    ASSERT_TRUE(ok) << "ContactsState callback not fired for empty array";
    EXPECT_TRUE(received.contacts.empty());
}

// =============================================================================
// Full packet — all sections in one datagram, all callbacks fire
// =============================================================================

TEST_F(DiscoIOInitTest, AllSectionsInOnePacketFireAllCallbacks)
{
    if (!init_ok_) GTEST_SKIP() << "init() failed";

    std::atomic<int> flight_count{0};
    std::atomic<int> nav_count{0};
    std::atomic<int> engine_count{0};
    std::atomic<int> mech_count{0};
    std::atomic<int> weapons_count{0};
    std::atomic<int> warnings_count{0};
    std::atomic<int> position_count{0};
    std::atomic<int> contacts_count{0};

    io_.onFlightUpdate  ([&](const FlightState&)   { flight_count.fetch_add(1);   });
    io_.onNavUpdate     ([&](const NavState&)       { nav_count.fetch_add(1);      });
    io_.onEngineUpdate  ([&](const EngineState&)    { engine_count.fetch_add(1);   });
    io_.onMechUpdate    ([&](const MechState&)      { mech_count.fetch_add(1);     });
    io_.onWeaponsUpdate ([&](const WeaponsState&)   { weapons_count.fetch_add(1);  });
    io_.onWarningsUpdate([&](const WarningsState&)  { warnings_count.fetch_add(1); });
    io_.onPositionUpdate([&](const PositionState&)  { position_count.fetch_add(1); });
    io_.onContactsUpdate([&](const ContactsState&)  { contacts_count.fetch_add(1); });

    const std::string payload = R"({
        "t":42.0,"ac":"F-4E-45MC",
        "flight":{"ias":200.0,"tas":210.0,"mach":0.31,"alt":6000.0,"agl":5900.0,"vs":0.0,"hdg":0.0,"aoa":0.0,"pitch":0.0,"bank":0.0,"yaw":0.0,"sideslip":0.0,"slip_ball":0.0,"gx":0.0,"gy":1.0,"gz":0.0,"vx":0.0,"vy":0.0,"vz":0.0,"wx":0.0,"wy":0.0,"wz":0.0},
        "nav":{"hsi_hdg":0.0,"hsi_course":0.0,"hsi_bearing":0.0,"hsi_dev":0.0,"glide_dev":0.0,"side_dev":0.0,"radar_alt":5900.0,"baro_mmhg":760.0,"mode":"","submode":"","acs":"","wp_num":0,"wp_speed":0.0,"wp_action":""},
        "engine":{"rpm_l":85.0,"rpm_r":85.0,"temp_l":660.0,"temp_r":660.0,"fuel_flow_l":0.9,"fuel_flow_r":0.9,"hyd_l":207.0,"hyd_r":207.0,"fuel_int":5000.0,"fuel_ext":0.0},
        "mech":{"gear":0.0,"flaps":0.0,"speedbrake":0.0,"hook":0.0,"canopy":0.0,"elev_l":0.0,"elev_r":0.0,"ail_l":0.0,"ail_r":0.0,"rudder":0.0},
        "weapons":{"station":0,"cannon":639,"chaff":60,"flare":30},
        "warnings":{"master_warn":false,"ap_on":false,"canopy_open":false,"stall":false,"gear_fail":false,"radar_fail":false,"eng_l_fail":false,"eng_r_fail":false},
        "position":{"lat":36.0,"lon":-116.0,"unit":"Test","group":"Test","coalition":2,"radar_on":false},
        "contacts":[{"id":9,"name":"Bogey","coal":1,"hdg":0.0,"alt":6000.0,"lat":36.1,"lon":-116.0,"dist":10000.0}]
    })";

    bool ok = injectAndWait(payload, [&]{
        return flight_count.load() >= 1 &&
               nav_count.load()    >= 1 &&
               engine_count.load() >= 1 &&
               mech_count.load()   >= 1 &&
               weapons_count.load()>= 1 &&
               warnings_count.load()>=1 &&
               position_count.load()>=1 &&
               contacts_count.load()>=1;
    }, 300);

    EXPECT_GE(flight_count.load(),   1) << "flight callback not fired";
    EXPECT_GE(nav_count.load(),      1) << "nav callback not fired";
    EXPECT_GE(engine_count.load(),   1) << "engine callback not fired";
    EXPECT_GE(mech_count.load(),     1) << "mech callback not fired";
    EXPECT_GE(weapons_count.load(),  1) << "weapons callback not fired";
    EXPECT_GE(warnings_count.load(), 1) << "warnings callback not fired";
    EXPECT_GE(position_count.load(), 1) << "position callback not fired";
    EXPECT_GE(contacts_count.load(), 1) << "contacts callback not fired";
    EXPECT_TRUE(ok) << "Not all callbacks fired within 300 ms";
}
