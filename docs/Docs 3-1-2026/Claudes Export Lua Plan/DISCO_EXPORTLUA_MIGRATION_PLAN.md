# Disco Flight Assistant — DCS-BIOS to Export.lua Migration Plan
## Part 1 of 2: Strategy, Phases, and C++ Implementation

**Version:** 1.0  
**Date:** March 2026  
**For:** Agentic AI coding assistant  
**Companion document:** `DISCO_EXPORTLUA_PLUGIN_REFERENCE.md` (Part 2)

---

## Guiding Principles for This Migration

1. **Never run both systems simultaneously.** DCS-BIOS infrastructure is deleted before Export.lua infrastructure is added, not alongside it.
2. **The layer swap is surgical.** Everything above `DCSBIOSInterface` (mode system, voice pipeline, UI, debug panel) is preserved and re-wired to the new interface, not rewritten.
3. **The UI behavior from the user's perspective must be identical** by the end of Phase 4. The Connection tab still shows a green light and an aircraft name. The Debug tab still shows received speech and outbound commands. Tabs, modes, and TTS work exactly as before.
4. **Each phase ends with a buildable, runnable application.** No phase leaves the application broken at commit.
5. **All Lua files go in `Saved Games\DCS\Scripts\Disco\`.** No modifications to DCS installation files. No DCS-BIOS required.

---

## Codebase Baseline (What Exists Before This Migration)

Based on the architecture documented in the implementation history, the following DCS-BIOS dependent components exist in the codebase at migration start. The coding agent must verify each file exists before proceeding.

### Files That Will Be Deleted

| File | Reason for Deletion |
|---|---|
| Any `DCSBIOSInterface.h` / `.cpp` | Core DCS-BIOS binary protocol parser — fully replaced |
| Any `DCSBIOSConnection.h` / `.cpp` | UDP connection wrapper for DCS-BIOS — fully replaced |
| Any `F4E_RWR_Addresses.h` | DCS-BIOS address mapping — replaced by argument table |
| Any remaining DCS-BIOS address map files | Not needed without DCS-BIOS |

### Files That Will Be Substantially Modified

| File | What Changes |
|---|---|
| `src/application.h` / `.cpp` | Remove DCSBIOSInterface member, add DiscoExportInterface |
| `src/ui/DiscoConnectionPanel.h` / `.cpp` | Update aircraft name source, connection detection label |
| `src/ui/DiscoDebugPanel.h` / `.cpp` | Rename DCS-BIOS output box to "Commands", update labels |
| `src/ui/MainFrame.h` / `.cpp` | Update UIEventType handlers for new event names |
| `src/ui_event_queue.h` | Update or add event types for new data model |
| `CMakeLists.txt` | Remove DCS-BIOS source files, add new source files |

### Files That Are Unaffected

| File | Notes |
|---|---|
| `src/audio/*` | Voice capture, ASR, TTS — no changes |
| `src/ai_crew_monitor/*` | Mode logic — no changes to data interface |
| `src/ui/DiscoModePanel.*` | Mode checkboxes / banter slider — no changes |
| `src/ui/DiscoSoundPanel.*` | Audio device selection — no changes |
| All theme/color/font code | No changes |

---

## Migration Phases Overview

| Phase | Title | Deliverable |
|---|---|---|
| 0 | Audit and Preparation | Complete inventory of all DCS-BIOS usages; no code changes |
| 1 | Delete DCS-BIOS Infrastructure | Clean build with DCS-BIOS removed; app runs without crashing |
| 2 | Build the Export.lua Plugin | Lua side ready; DCS sends data to nothing yet |
| 3 | Build DiscoExportInterface (C++) | C++ receiver parses Export.lua data; flight data flows |
| 4 | Wire Aircraft Name and Connection Light | Connection tab fully functional |
| 5 | Wire Cockpit Command Sending | Voice commands reach cockpit via performClickableAction |
| 6 | Wire Argument Monitoring | Cockpit argument deltas reach Disco event system |
| 7 | Update Debug Panel | Debug tab reflects new interface correctly |
| 8 | Installer and Setup Documentation | User can install and run without DCS-BIOS |

---

## Phase 0 — Audit and Preparation

**No code changes in this phase. Audit only.**

### Step 0.1 — Full DCS-BIOS usage search

Search the entire codebase for every occurrence of the following strings. Record the file path and line number for each match. This list becomes the complete checklist of changes required.

Strings to search:
```
DCSBIOSInterface
DCSBIOSConnection
RegisterAddress
ProcessFrame
AppendDCSBIOS
EVT_DEBUG_DCSBIOS_SENT
UIEventType::DCSBIOS
UIEventType::AIRCRAFT_NAME
UIEventType::CONNECTION_STATUS
0x2D0C
0x2D14
0x2D18
0x0000  (search in context of AircraftName only)
port 7778
UDP.*7778
dcs-bios
DCS-BIOS
dcs_bios
BIOS.lua
```

### Step 0.2 — Document the existing UIEventType enum

Open `src/ui_event_queue.h` (or wherever UIEventType is defined) and record the complete current enum. These event types will be partially renamed and partially extended in Phase 3.

### Step 0.3 — Document the existing DCSBIOSInterface public API

Open the `DCSBIOSInterface` header and record every public method. For each method, document what Disco currently calls it for. This maps each DCS-BIOS capability to its replacement in the new architecture.

Expected public API (verify against actual code):
```
DCSBIOSInterface::Connect(port)           → replaced by DiscoExportInterface::StartListening(port)
DCSBIOSInterface::RegisterAddress(...)    → replaced by DiscoExportInterface::RegisterArgument(...)
DCSBIOSInterface::SendCommand(string)     → replaced by DiscoExportInterface::SendClick(device, cmd, value)
DCSBIOSInterface::IsConnected()           → replaced by DiscoExportInterface::IsConnected()
```

### Step 0.4 — Identify the aircraft name read path

Search for where the `AircraftName` DCS-BIOS address (0x0000) result is stored and how it reaches `DiscoConnectionPanel::SetAircraftName()`. Map the complete call chain:

```
[DCS-BIOS address 0x0000 callback]
  → [stores string somewhere]
    → [posts UIEvent or calls method]
      → [DiscoConnectionPanel::SetAircraftName(str)]
        → [m_aircraftLabel->SetLabel(str)]
```

In the new architecture, aircraft name comes from the Export.lua plugin's `self_data.type` field. The call chain will be similar but the source changes from a DCS-BIOS callback to a JSON field parse.

### Step 0.5 — Identify the connection light logic

Search for where `DiscoStatusLight::SetConnected(true/false)` is called on the Connection tab's light. The current logic is presumably: connected = receiving valid DCS-BIOS frames. In the new architecture: connected = received a valid JSON packet from Export.lua within the last 2 seconds. Document the current logic completely.

**Phase 0 complete when:** All usages are catalogued and every audit question above is answered. No code has changed.

---

## Phase 1 — Delete DCS-BIOS Infrastructure

**Objective:** Remove all DCS-BIOS code. The application must still compile and run after this phase, but the Connection tab will show a disconnected (red) light and the Debug tab will show nothing — this is expected and temporary.

### Step 1.1 — Remove DCS-BIOS source files from CMakeLists.txt

In `CMakeLists.txt`, find the `add_executable` or `target_sources` block that lists source files. Remove:
- `DCSBIOSInterface.cpp`
- `DCSBIOSConnection.cpp`
- Any address-map cpp files
- `F4E_RWR_Addresses.h` (if listed)

Do not delete the actual files yet — just remove them from the build. Compile and fix any resulting errors before deleting.

### Step 1.2 — Remove includes

In every file that includes DCS-BIOS headers, remove the include directives:
```cpp
// Remove these:
#include "DCSBIOSInterface.h"
#include "DCSBIOSConnection.h"
#include "F4E_RWR_Addresses.h"
// ... any others found in Phase 0 audit
```

### Step 1.3 — Stub out all DCS-BIOS call sites

For each call site found in the Phase 0 audit, replace the call with a stub that compiles but does nothing. Do not leave the logic in place — fully remove it. Examples:

```cpp
// BEFORE (in application.cpp or equivalent):
m_dcsBios->Connect(7778);
m_dcsBios->RegisterAddress(0x0000, 16, &OnAircraftNameReceived);

// AFTER (stubs):
// DCS-BIOS removed — replaced in Phase 3 by DiscoExportInterface
// m_dcsBios->Connect(7778);
// m_dcsBios->RegisterAddress(0x0000, 16, &OnAircraftNameReceived);
```

**Do not leave dead `if (m_dcsBios)` blocks.** Remove the call entirely with a comment explaining what will replace it.

### Step 1.4 — Remove the DCSBIOSInterface member variable

In the Application class (or wherever the `DCSBIOSInterface` is owned), remove the member variable declaration:
```cpp
// Remove:
std::unique_ptr<DCSBIOSInterface> m_dcsBios;
// or
DCSBIOSInterface* m_dcsBios;
```

Replace with a placeholder comment:
```cpp
// TODO Phase 3: std::unique_ptr<DiscoExportInterface> m_exportInterface;
```

### Step 1.5 — Handle UIEvents that came from DCS-BIOS

For each UIEvent handler that was triggered by DCS-BIOS data (aircraft name, connection status), add a temporary placeholder that sets a known-bad value:

```cpp
// In DiscoConnectionPanel or MainFrame, where DCS-BIOS connection events were handled:
// Temporarily: always show disconnected state until Phase 4
m_connectionLight->SetConnected(false);
m_aircraftLabel->SetLabel(wxT("Disconnected — migration in progress"));
```

### Step 1.6 — Comment out the AppendDCSBIOS call site

In `DiscoDebugPanel`, find where outbound commands were fed to `AppendDCSBIOS()`. Comment it out:
```cpp
// AppendDCSBIOS() call removed — DCS-BIOS deleted.
// Will be replaced in Phase 7 by AppendCommand() fed from DiscoExportInterface.
```

### Step 1.7 — Delete the DCS-BIOS source files

Now physically delete from disk:
- `DCSBIOSInterface.h` / `.cpp`
- `DCSBIOSConnection.h` / `.cpp`  
- Address map files
- Any DCS-BIOS Lua wrapper files that were part of the project

### Step 1.8 — Verify clean build

```
cmake --build out/build/x64-release --target DiscoFlightAssistant
```

**Expected result:** Clean build, zero warnings related to DCS-BIOS. Application launches. Connection tab shows red light. Debug tab shows received speech (ASR still works) but command box is empty. Mode tab and Sound tab are fully functional.

**Phase 1 complete when:** Zero DCS-BIOS code remains in the codebase. App builds and runs.

---

## Phase 2 — Build the Export.lua Plugin (Lua Side)

**See Part 2 of this plan (`DISCO_EXPORTLUA_PLUGIN_REFERENCE.md`) for the complete Lua implementation.**

This phase creates the two Lua files that live in the user's DCS installation. No C++ changes in this phase.

### Step 2.1 — Create the plugin directory structure

Create or document the target directory in the Disco project's `dist` or `install` folder:
```
disco-installer/
  DCS_Scripts/
    Disco/
      DiscoExport.lua       ← main Export.lua plugin (see Part 2)
      DiscoArguments.lua    ← argument monitoring table (see Part 2)
```

These files are deployed to `%USERPROFILE%\Saved Games\DCS\Scripts\Disco\` during installation.

### Step 2.2 — Create the Export.lua chain-load snippet

Create the snippet that must be added to the user's `Saved Games\DCS\Scripts\Export.lua`:
```lua
-- DISCO FLIGHT ASSISTANT
-- Add these lines to your Export.lua to enable Disco integration.
-- Disco does not require DCS-BIOS. Remove any DCS-BIOS dofile() calls
-- from this file if you are not using other DCS-BIOS dependent software.
local discoOk, discoErr = pcall(function()
    local lfs = require("lfs")
    dofile(lfs.writedir() .. "Scripts\\Disco\\DiscoExport.lua")
end)
if not discoOk then
    log.write("DISCO", log.ERROR, "DiscoExport.lua failed to load: " .. tostring(discoErr))
end
-- END DISCO FLIGHT ASSISTANT
```

Document that this snippet replaces any existing DCS-BIOS dofile line. If users want to keep DCS-BIOS for other tools (StreamDeck, Helios), the DCS-BIOS and Disco lines can coexist — but Disco itself no longer depends on DCS-BIOS.

### Step 2.3 — Implement DiscoExport.lua and DiscoArguments.lua

Follow Part 2 of this plan completely. The Lua implementation must be complete and tested in DCS before Phase 3 begins.

**Test criteria for Phase 2:**
1. Launch DCS with the F-4E in a mission.
2. Open DCS's `dcs.log` (`Saved Games\DCS\Logs\dcs.log`).
3. Confirm no DISCO error entries.
4. Using `netstat -an` or Wireshark, confirm UDP packets are being sent on port 7779.
5. Using `nc -u -l 7779` (netcat) or a simple Python UDP listener, capture and print the incoming JSON. Verify all expected fields are present and reasonable (ias, alt, mach, etc.).
6. Speak into the microphone (DCS has no microphone, this is just a network test). Confirm packets still arrive every frame.

**Phase 2 complete when:** Export.lua is sending valid JSON to port 7779 and the format matches the spec in Part 2.

---

## Phase 3 — Build DiscoExportInterface (C++ Receiver)

**Objective:** Replace the deleted `DCSBIOSInterface` with a new `DiscoExportInterface` class that receives and parses the Export.lua JSON stream. Flight data (IAS, alt, heading, etc.) begins flowing into the application.

### Step 3.1 — Create DiscoExportInterface.h

```cpp
#pragma once
#include <wx/wx.h>
#include <string>
#include <unordered_map>
#include <functional>
#include <thread>
#include <atomic>
#include <chrono>

// Ownship flight state received from Export.lua
struct OwnshipState {
    double modelTime   = 0.0;
    float  ias_ms      = 0.0f;   // Indicated airspeed m/s
    float  tas_ms      = 0.0f;   // True airspeed m/s
    float  mach        = 0.0f;
    float  alt_msl     = 0.0f;   // Barometric altitude meters
    float  alt_agl     = 0.0f;   // Radar altitude meters
    float  vs_ms       = 0.0f;   // Vertical speed m/s
    float  hdg_rad     = 0.0f;   // Magnetic heading radians
    float  aoa_rad     = 0.0f;   // Angle of attack radians
    float  fuel_int_kg = 0.0f;
    float  fuel_ext_kg = 0.0f;
    float  rpm_left    = 0.0f;   // Engine RPM %
    float  rpm_right   = 0.0f;
    std::string aircraftType;     // e.g., "F-4E"
};

// Callback types
using OwnshipCallback  = std::function<void(const OwnshipState&)>;
using ArgumentCallback = std::function<void(int argNum, float newValue, float oldValue)>;
using ConnectionCallback = std::function<void(bool connected)>;

class DiscoExportInterface {
public:
    explicit DiscoExportInterface(wxEvtHandler* eventSink);
    ~DiscoExportInterface();

    // Lifecycle
    bool StartListening(uint16_t receivePort = 7779,
                        const std::string& sendHost = "127.0.0.1",
                        uint16_t sendPort = 7780);
    void Stop();

    // Data access
    bool         IsConnected() const;
    OwnshipState GetCurrentState() const;
    float        GetArgumentValue(int argNum) const;

    // Callbacks (called on the main thread via wxQueueEvent)
    void SetOwnshipCallback(OwnshipCallback cb)   { m_ownshipCb = cb; }
    void SetConnectionCallback(ConnectionCallback cb) { m_connCb = cb; }

    // Argument monitoring
    // Register an argument to monitor. Callback fires on any value change.
    void RegisterArgument(int argNum, const std::string& name, ArgumentCallback cb);
    void UnregisterArgument(int argNum);

    // Command sending
    // Sends a performClickableAction command to the Export.lua plugin.
    // device_id and cmd_id come from the F-4E clickabledata.lua lookup.
    bool SendClick(int deviceId, int cmdId, float value);

    // Heartbeat timeout: how long without a packet before IsConnected() = false (ms)
    void SetHeartbeatTimeoutMs(int ms) { m_heartbeatTimeoutMs = ms; }

private:
    // Receive thread
    void ReceiveThreadFunc();
    void ParsePacket(const std::string& json);
    void CheckHeartbeat();

    // Argument delta tracking
    struct ArgEntry {
        std::string      name;
        float            lastValue = 0.0f;
        ArgumentCallback callback;
    };

    wxEvtHandler*  m_eventSink = nullptr;
    OwnshipCallback    m_ownshipCb;
    ConnectionCallback m_connCb;

    std::unordered_map<int, ArgEntry> m_arguments;
    OwnshipState   m_currentState;
    mutable std::mutex m_stateMutex;

    std::thread    m_receiveThread;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_connected{false};

    // Sockets (platform specific — use WinSock2 or POSIX)
    int  m_recvSocket = -1;
    int  m_sendSocket = -1;
    std::string m_sendHost;
    uint16_t    m_sendPort = 7780;

    // Heartbeat
    std::chrono::steady_clock::time_point m_lastPacketTime;
    int m_heartbeatTimeoutMs = 2000;

    // Connection state change tracking
    bool m_lastReportedConnected = false;
};
```

### Step 3.2 — Create DiscoExportInterface.cpp — Receive Thread

The receive thread runs a blocking UDP recv loop. On each received datagram, it calls `ParsePacket()`. It is the only thread that reads the socket.

```cpp
void DiscoExportInterface::ReceiveThreadFunc() {
    constexpr int BUFFER_SIZE = 8192;
    char buf[BUFFER_SIZE];

    while (m_running.load()) {
        // Blocking recv with 100ms timeout (set via SO_RCVTIMEO at socket init)
        int received = recv(m_recvSocket, buf, BUFFER_SIZE - 1, 0);

        if (received > 0) {
            buf[received] = '\0';
            m_lastPacketTime = std::chrono::steady_clock::now();

            // Update connection state
            if (!m_connected.load()) {
                m_connected.store(true);
                // Notify main thread
                auto* evt = new wxCommandEvent(EVT_EXPORT_CONNECTION_CHANGED);
                evt->SetInt(1);
                wxQueueEvent(m_eventSink, evt);
            }

            ParsePacket(std::string(buf, received));
        }

        // Check for heartbeat timeout regardless of recv result
        CheckHeartbeat();
    }
}

void DiscoExportInterface::CheckHeartbeat() {
    if (!m_connected.load()) return;

    auto now    = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                       now - m_lastPacketTime).count();

    if (elapsed > m_heartbeatTimeoutMs) {
        m_connected.store(false);
        auto* evt = new wxCommandEvent(EVT_EXPORT_CONNECTION_CHANGED);
        evt->SetInt(0);
        wxQueueEvent(m_eventSink, evt);
    }
}
```

### Step 3.3 — Create DiscoExportInterface.cpp — JSON Parser

Use a minimal JSON parser. Options in order of preference:
1. **nlohmann/json** (header-only, MIT licensed) — preferred, add as a single-header include
2. **RapidJSON** (header-only, MIT) — faster for high-frequency parsing
3. A hand-rolled minimal parser for the known fixed JSON structure — acceptable given the schema is controlled

The JSON schema from Export.lua is simple and fixed (see Part 2). A hand-rolled parser is viable:

```cpp
void DiscoExportInterface::ParsePacket(const std::string& json) {
    // Using nlohmann/json:
    try {
        auto j = nlohmann::json::parse(json);

        OwnshipState state;
        state.modelTime   = j.value("t",    0.0);
        state.ias_ms      = j.value("ias",  0.0f);
        state.tas_ms      = j.value("tas",  0.0f);
        state.mach        = j.value("mach", 0.0f);
        state.alt_msl     = j.value("alt",  0.0f);
        state.alt_agl     = j.value("agl",  0.0f);
        state.vs_ms       = j.value("vs",   0.0f);
        state.hdg_rad     = j.value("hdg",  0.0f);
        state.aoa_rad     = j.value("aoa",  0.0f);
        state.fuel_int_kg = j.value("fi",   0.0f);
        state.fuel_ext_kg = j.value("fe",   0.0f);
        state.rpm_left    = j.value("rpmL", 0.0f);
        state.rpm_right   = j.value("rpmR", 0.0f);
        state.aircraftType = j.value("ac",  std::string(""));

        // Update current state under lock
        {
            std::lock_guard<std::mutex> lock(m_stateMutex);
            m_currentState = state;
        }

        // Fire ownship callback on main thread
        if (m_ownshipCb) {
            auto cb = m_ownshipCb;
            auto st = state;
            auto* evt = new wxCommandEvent(EVT_EXPORT_OWNSHIP_UPDATE);
            // Store state in event — use a shared_ptr or post via lambda
            // (see note below on event payload pattern)
            wxQueueEvent(m_eventSink, evt);
        }

        // Process argument deltas
        if (j.contains("args") && j["args"].is_object()) {
            std::lock_guard<std::mutex> lock(m_stateMutex);
            for (auto& [keyStr, val] : j["args"].items()) {
                int argNum = std::stoi(keyStr);
                float newVal = val.get<float>();

                auto it = m_arguments.find(argNum);
                if (it != m_arguments.end()) {
                    float oldVal = it->second.lastValue;
                    it->second.lastValue = newVal;

                    if (std::abs(newVal - oldVal) > 0.01f) {
                        // Fire argument callback on main thread
                        auto cb = it->second.callback;
                        auto* argEvt = new wxCommandEvent(EVT_EXPORT_ARG_CHANGED);
                        // Pack argNum, newVal, oldVal into event
                        wxQueueEvent(m_eventSink, argEvt);
                    }
                }
            }
        }

    } catch (const std::exception& e) {
        wxLogDebug("DiscoExportInterface: JSON parse error: %s", e.what());
    }
}
```

**Note on event payload pattern:** `wxCommandEvent` can carry an `int` (via `SetInt()`) and a `wxString` (via `SetString()`). For structured data like `OwnshipState`, use a thread-safe queue alongside the event: push the data to a `std::queue` protected by a mutex, then post an event. The event handler on the main thread pops from the queue. This is the same pattern DCS-BIOS used with `wxQueueEvent`.

### Step 3.4 — Implement SendClick()

```cpp
bool DiscoExportInterface::SendClick(int deviceId, int cmdId, float value) {
    if (!m_connected.load()) return false;

    char buf[64];
    int len = snprintf(buf, sizeof(buf), "CLICK %d %d %.4f\n", deviceId, cmdId, value);

    sockaddr_in dest{};
    dest.sin_family      = AF_INET;
    dest.sin_port        = htons(m_sendPort);
    inet_pton(AF_INET, m_sendHost.c_str(), &dest.sin_addr);

    int sent = sendto(m_sendSocket, buf, len, 0,
                      reinterpret_cast<sockaddr*>(&dest), sizeof(dest));
    return sent == len;
}
```

### Step 3.5 — Define new UIEventType entries

In `src/ui_event_queue.h`, add (or replace the DCS-BIOS entries with) the following:

```cpp
enum class UIEventType {
    // --- Export Interface Events ---
    EXPORT_CONNECTION_CHANGED,   // replaces former DCS-BIOS connection event
                                 // int payload: 1 = connected, 0 = disconnected
    EXPORT_OWNSHIP_UPDATE,       // OwnshipState is available via GetCurrentState()
    EXPORT_ARG_CHANGED,          // An argument crossing a threshold
                                 // payload: packed argNum + value

    // --- Voice / ASR Events (unchanged) ---
    ASR_TRANSCRIPTION_RECEIVED,
    TTS_STATE_CHANGED,

    // --- Mode Events (unchanged) ---
    MODE_CHANGED,

    // ... preserve all other existing non-DCS-BIOS event types
};
```

### Step 3.6 — Wire DiscoExportInterface into the Application class

In `application.cpp` (or wherever the Application initializes its subsystems):

```cpp
// In Application::Initialize() or equivalent:

// Phase 3 TODO comment removed — wire it in:
m_exportInterface = std::make_unique<DiscoExportInterface>(this);

m_exportInterface->SetConnectionCallback([this](bool connected) {
    // This is called on the main thread (via wxQueueEvent)
    OnExportConnectionChanged(connected);
});

m_exportInterface->SetOwnshipCallback([this](const OwnshipState& state) {
    // Called on main thread — update any state consumers
    OnOwnshipUpdate(state);
});

if (!m_exportInterface->StartListening(7779, "127.0.0.1", 7780)) {
    wxLogError("DiscoExportInterface: failed to bind UDP port 7779");
}
```

### Step 3.7 — Build and test Phase 3

```
cmake --build out/build/x64-release --target DiscoFlightAssistant
```

With DCS running an F-4E mission and `DiscoExport.lua` active:

1. Launch Disco.
2. `OnExportConnectionChanged(true)` should fire within 2 seconds.
3. Add a temporary `wxLogDebug("IAS: %.1f kts", state.ias_ms * 1.94384f)` inside `OnOwnshipUpdate()`.
4. Verify IAS is updating in the debug log at the packet rate.
5. Test disconnect: pause DCS (`Esc` to mission pause). After 2 seconds, `OnExportConnectionChanged(false)` should fire.

**Phase 3 complete when:** OwnshipState data is flowing into Disco.exe from DCS with correct values. Connection detection based on heartbeat is working.

---

## Phase 4 — Wire Aircraft Name and Connection Light

**Objective:** The Connection tab displays the correct aircraft name and shows a green light when DCS is running.

### Step 4.1 — Implement OnExportConnectionChanged() in Application

```cpp
void Application::OnExportConnectionChanged(bool connected) {
    // Post to MainFrame or directly to DiscoConnectionPanel
    auto* evt = new wxCommandEvent(EVT_EXPORT_CONNECTION_CHANGED);
    evt->SetInt(connected ? 1 : 0);
    wxQueueEvent(m_mainFrame, evt);
}
```

### Step 4.2 — Update DiscoConnectionPanel to handle new events

```cpp
// In DiscoConnectionPanel constructor:
Bind(EVT_EXPORT_CONNECTION_CHANGED, [this](wxCommandEvent& e) {
    bool connected = (e.GetInt() != 0);
    m_connectionLight->SetConnected(connected);
    if (!connected) {
        m_aircraftLabel->SetLabel(wxT("Not Connected"));
    }
    m_connectionLight->Refresh();
});

Bind(EVT_EXPORT_OWNSHIP_UPDATE, [this](wxCommandEvent& e) {
    // Get state from the export interface (passed via application reference or shared state)
    const OwnshipState& state = wxGetApp().GetExportInterface().GetCurrentState();
    if (!state.aircraftType.empty()) {
        m_aircraftLabel->SetLabel(wxString::FromUTF8(state.aircraftType));
    } else {
        m_aircraftLabel->SetLabel(wxT("Unknown Aircraft"));
    }
});
```

### Step 4.3 — Update Connection tab labels

The Connection tab was previously labeled around "DCS-BIOS" (e.g., "UDP Port: 7778"). Update these:

| Old Label | New Label |
|---|---|
| "DCS-BIOS Connection" | "DCS Connection" |
| "UDP Port: 7778" | "Export Port: 7779" |
| "Active Aircraft Module" | "Aircraft" |
| "DCS-BIOS Version" (if present) | Remove entirely |

### Step 4.4 — Test Phase 4

1. Launch DCS with F-4E mission. Launch Disco.
2. Connection tab: light turns green within 2 seconds.
3. Aircraft label shows "F-4E" (or whatever string `LoGetSelfData()` returns for the F-4E type name — see Part 2 for the exact field).
4. Close DCS (or stop mission). After heartbeat timeout, light turns red and label shows "Not Connected".

**Phase 4 complete when:** Connection tab is fully functional with correct aircraft name and heartbeat-based connection detection.

---

## Phase 5 — Wire Cockpit Command Sending

**Objective:** Voice commands that previously sent DCS-BIOS formatted strings now use `SendClick()` via the cockpit command table.

### Step 5.1 — Create DiscoCommandTable.h

```cpp
#pragma once
#include <string>
#include <unordered_map>
#include <vector>
#include <optional>

struct CockpitClick {
    int   deviceId;
    int   cmdId;
    float value;
    std::string description;   // Human-readable for debug log
};

// A named action maps to one or more CockpitClick operations
// (some actions require multiple clicks, e.g., guarded switches)
using CockpitAction = std::vector<CockpitClick>;

class DiscoCommandTable {
public:
    // Load from JSON file (see Step 5.2)
    bool LoadFromFile(const std::string& jsonPath);

    // Look up a named action (e.g., "MASTER_ARM_ON", "RWR_HANDOFF")
    std::optional<CockpitAction> FindAction(const std::string& actionName) const;

    // List all available actions (for debug / mode documentation)
    std::vector<std::string> GetAllActionNames() const;

private:
    std::unordered_map<std::string, CockpitAction> m_actions;
};
```

### Step 5.2 — Create F4E_CommandTable.json

This file lives in Disco's data directory. It maps intent names (used by the voice command pipeline) to specific `performClickableAction` calls. The device IDs and command IDs come from the F-4E's `clickabledata.lua`.

**The coding agent must populate this table by reading the F-4E clickabledata.lua for each command.**

```json
{
  "aircraft": "F-4E",
  "version": "1.0",
  "actions": {
    "MASTER_ARM_ON": [
      { "deviceId": 3, "cmdId": 3011, "value": 1.0,
        "description": "Master Arm switch ON" }
    ],
    "MASTER_ARM_OFF": [
      { "deviceId": 3, "cmdId": 3011, "value": 0.0,
        "description": "Master Arm switch OFF" }
    ],
    "RWR_HANDOFF": [
      { "deviceId": 6, "cmdId": 3147, "value": 1.0,
        "description": "RWR HANDOFF button press" }
    ],
    "RWR_POWER_ON": [
      { "deviceId": 6, "cmdId": 3155, "value": 1.0,
        "description": "RWR System Power ON" }
    ],
    "GEAR_DOWN": [
      { "deviceId": 2, "cmdId": 2001, "value": 1.0,
        "description": "Landing gear handle DOWN" }
    ],
    "GEAR_UP": [
      { "deviceId": 2, "cmdId": 2001, "value": 0.0,
        "description": "Landing gear handle UP" }
    ]
  }
}
```

**Important:** The `deviceId` and `cmdId` values above are placeholders. The coding agent must find the correct values from `clickabledata.lua`. See Phase 5.4 for how to do this.

### Step 5.3 — Update the voice command dispatch pipeline

Find wherever voice command intents are dispatched to cockpit actions (this is in the mode-specific handlers, likely in `ai_crew_monitor` or equivalent). Replace the DCS-BIOS string send with a command table lookup:

```cpp
// BEFORE (DCS-BIOS era):
// m_dcsBios->SendCommand("UFC_MASTER_ARM 1\n");

// AFTER (Export.lua era):
auto action = m_commandTable->FindAction("MASTER_ARM_ON");
if (action) {
    for (const auto& click : *action) {
        wxLogDebug("Sending click: %s", click.description);
        m_exportInterface->SendClick(click.deviceId, click.cmdId, click.value);
        // Inter-click delay for multi-step actions (if needed)
        if (&click != &action->back()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
} else {
    wxLogWarning("No command table entry for action: MASTER_ARM_ON");
}
```

### Step 5.4 — Build the F-4E command table from clickabledata.lua

**This is a research task, not a blind coding task.** The coding agent must:

1. Open: `[DCS Install]\Mods\aircraft\F-4E\Cockpit\Scripts\clickabledata.lua`
2. For each action Disco currently supports, find the corresponding entry in `clickabledata.lua`
3. Extract `cockpit_device_id`, `down` (or `up`) command number, and `value_down` / `value_up`
4. Populate `F4E_CommandTable.json` with the verified values

Search pattern in `clickabledata.lua` — each entry looks like:
```lua
elements["PTR-MASTER-ARM"] = default_2_position_tumb_v2(_("Master Arm switch"), devices.ARMAMENT, arm_commands.MasterArmSw, 3011, 0, 1, false, false, {0,1}, {0,1})
```
Where:
- `devices.ARMAMENT` is the device ID (look up the value in `devices.lua`)
- `arm_commands.MasterArmSw` is the command ID (look up in the relevant commands file)
- `3011` may be the argument number (different from command ID)

**Note on command ID vs argument number:** In DCS clickabledata, `down` is the command for clicking the element, and `arg` is the argument number for reading it. They are different integers. `performClickableAction` uses the command ID (`down`), and `get_argument_value` uses the `arg` number. Do not mix these up.

### Step 5.5 — Update Debug panel command output

The Debug panel's "DCS-BIOS Code" textbox was showing outbound commands. In Phase 7 this will be updated to show the click commands instead. For now, add a temporary direct call:

```cpp
// In the command dispatch code, after SendClick():
wxString cmdStr = wxString::Format("[%s] CLICK %d %d %.2f", 
    GetTimestampStr(), click.deviceId, click.cmdId, click.value);
m_debugPanel->AppendCommand(cmdStr);   // rename AppendDCSBIOS to AppendCommand in Phase 7
```

### Step 5.6 — Test Phase 5

With DCS running F-4E mission, Disco connected:
1. Speak a direct control command.
2. Verify Received box in Debug tab shows the transcription.
3. Verify a CLICK command is sent (visible in Disco's debug log).
4. Verify the corresponding switch moves in the F-4E 3D cockpit.

**Phase 5 complete when:** At least one end-to-end voice command produces a cockpit action via `performClickableAction`.

---

## Phase 6 — Wire Argument Monitoring

**Objective:** Cockpit argument value changes (specifically for indicator lights) reach the Disco event system. This is the replacement for the failed DCS-BIOS RWR indicator integration, done correctly this time.

### Step 6.1 — Run Witchcraft argument discovery for RWR indicators

**This step must be done manually in DCS before any code is written.**

Follow the Witchcraft discovery process documented in `DISCO_DCS_INTERFACE_RESEARCH.md` Section 10 for each of the following F-4E cockpit states:

| Target Indicator | Test Condition | Expected: arg changes from → to |
|---|---|---|
| MISSILE LAUNCH light | Fly into SAM missile launch | 0.0 → 1.0 |
| ACTIVITY light | SAM guidance commands received | 0.0 → 1.0 |
| HANDOFF mode indicator | Press HANDOFF button | 0.0 → 1.0 |
| UNKNOWN emitter indicator | Unknown emitter detected | 0.0 → 1.0 |
| RWR System Power light | Power RWR on/off | 0.0 → 1.0 |

Record the discovered argument numbers. If argument numbers are found, also note whether they respond on device 0 or a different device ID.

**If an argument does NOT change during the test** (as happened with DCS-BIOS), note which device IDs to also check using `GetDevice(1)` through `GetDevice(20)` in the Witchcraft loop, since the indicator may be on a non-zero device.

### Step 6.2 — Populate DiscoArguments.lua with discovered values

In Part 2 (the Lua plugin), update `DiscoArguments.lua` with the real argument numbers found in Step 6.1. The Part 2 file has placeholder values (999, etc.) where real values must be substituted.

### Step 6.3 — Register arguments with DiscoExportInterface

In `Application::Initialize()` (after `StartListening()`):

```cpp
// Register RWR indicator arguments — use actual numbers from Step 6.1
m_exportInterface->RegisterArgument(
    ACTUAL_LAUNCH_ARG_NUM,   // e.g., 156
    "rwr_launch",
    [this](int argNum, float newVal, float oldVal) {
        bool isOn = (newVal > 0.5f);
        bool wasOn = (oldVal > 0.5f);
        if (isOn && !wasOn) {
            m_wsoResponder->OnLaunchDetected();
        }
    }
);

m_exportInterface->RegisterArgument(
    ACTUAL_ACTIVITY_ARG_NUM,
    "rwr_activity",
    [this](int argNum, float newVal, float oldVal) {
        bool isOn = (newVal > 0.5f);
        bool wasOn = (oldVal > 0.5f);
        if (isOn && !wasOn) m_wsoResponder->OnActivityDetected();
        if (!isOn && wasOn) m_wsoResponder->OnActivityCleared();
    }
);

// ... repeat for each registered argument
```

### Step 6.4 — Test Phase 6

With DCS running F-4E in a mission with SAM threats active:
1. Fly into SAM engagement zone.
2. Verify Disco speaks a launch warning when MISSILE LAUNCH light illuminates in 3D cockpit.
3. Verify no false positives during normal flight.
4. Verify ACTIVITY warning fires correctly when SAM locks on.

**Phase 6 complete when:** At least the MISSILE LAUNCH argument callback fires correctly. Remaining indicators can be added incrementally as their argument numbers are discovered.

---

## Phase 7 — Update Debug Panel

**Objective:** Remove all DCS-BIOS language from the Debug tab UI. The tab now reflects the Export.lua architecture.

### Step 7.1 — Rename AppendDCSBIOS to AppendCommand

In `DiscoDebugPanel.h`:
```cpp
// RENAME: was AppendDCSBIOS()
void AppendCommand(const wxString& commandText);
```

In `DiscoDebugPanel.cpp`, rename the implementation. The behavior is identical — timestamped text appended to the command textbox. Update the caller in Phase 5 Step 5.5 if not already done.

### Step 7.2 — Update the Debug tab Mode dropdown description

The Debug tab Mode dropdown description for each mode now reflects the Export.lua command path, not DCS-BIOS. Update the dropdown item strings:

| Mode | New description in dropdown |
|---|---|
| Direct Pilot Control | Shows Export.lua click commands |
| Pilot Semi-Automation | Shows Export.lua click commands |
| Information Mode | No commands sent (TTS only) |
| Educational Mode | No commands sent (TTS only) |
| Direct WSO/RIO Control | Shows Export.lua click commands |
| WSO/RIO Task Automation | Shows Export.lua click commands |
| Banter Mode | No commands sent (TTS only) |

### Step 7.3 — Update the command textbox label

In the Debug tab UI construction code, change the static text label:
```cpp
// BEFORE:
new wxStaticText(panel, wxID_ANY, wxT("DCS-BIOS Code:"))

// AFTER:
new wxStaticText(panel, wxID_ANY, wxT("Commands Sent:"))
```

### Step 7.4 — Update the "disabled for non-control modes" logic

The command textbox is disabled (grayed out) when the selected mode produces no commands. This logic is unchanged — only the label changes.

### Step 7.5 — Final build and full regression test

```
cmake --build out/build/x64-release --target DiscoFlightAssistant
```

Run the complete regression test:
1. Launch DCS with F-4E, Disco running. Green light, aircraft name correct.
2. Debug tab — all modes — no flooding, no spurious text.
3. Educational mode: speak a question → Received box updates → TTS plays → TTS light green then red.
4. Direct Pilot Control: speak a command → Received box updates → Commands Sent box shows one CLICK line → cockpit switch moves.
5. Banter mode: speak anything → Received box → TTS → light cycle.
6. Light mode / Dark mode switch: all panels update.
7. Exit and relaunch: state restored.

**Phase 7 complete when:** All regression tests pass. No DCS-BIOS language in any UI element.

---

## Phase 8 — Installer and Setup Documentation

**Objective:** Users can install Disco and connect it to DCS without installing DCS-BIOS.

### Step 8.1 — Update CMakeLists.txt install rules

Add install rules for the Lua plugin files:

```cmake
# Install Disco DCS plugin files
install(FILES
    ${CMAKE_SOURCE_DIR}/dcs_plugin/DiscoExport.lua
    ${CMAKE_SOURCE_DIR}/dcs_plugin/DiscoArguments.lua
    DESTINATION "DCS_Plugin"
)

install(FILES
    ${CMAKE_SOURCE_DIR}/dcs_plugin/Export_lua_snippet.lua
    DESTINATION "DCS_Plugin"
    RENAME "README_Export_lua.txt"
)
```

### Step 8.2 — Create INSTALL.md

Create `INSTALL.md` at the project root:

```markdown
# Disco Flight Assistant — Installation

## Requirements
- DCS World (any version that includes F-4E Phantom II module)
- Windows 10/11
- **DCS-BIOS is NOT required**

## Steps

### 1. Install Disco
Run DiscoFlightAssistant_Setup.exe (or copy the Disco folder to your desired location).

### 2. Install the DCS Plugin
Copy the contents of the `DCS_Plugin` folder to:
`%USERPROFILE%\Saved Games\DCS\Scripts\Disco\`

Create the `Disco` folder if it does not exist.

### 3. Edit your Export.lua
Open (or create if missing): `%USERPROFILE%\Saved Games\DCS\Scripts\Export.lua`

Add the following lines:
[contents of Export_lua_snippet.lua]

### 4. Launch DCS, then launch Disco
The Connection tab should show a green light within a few seconds.

## Uninstall
Delete the `Disco` folder from `Saved Games\DCS\Scripts\`.
Remove the Disco lines from Export.lua.
```

### Step 8.3 — Remove DCS-BIOS from any existing installation documentation

Search all `.md`, `.txt`, and CMake files for references to DCS-BIOS installation requirements. Remove or update them.

---

## Summary: Complete File Change List

### Files Deleted
- `src/dcs/DCSBIOSInterface.h`
- `src/dcs/DCSBIOSInterface.cpp`
- `src/dcs/DCSBIOSConnection.h` (if separate)
- `src/dcs/DCSBIOSConnection.cpp` (if separate)
- `src/dcs/F4E_RWR_Addresses.h`
- Any other DCS-BIOS wrapper files found in Phase 0 audit

### Files Created
- `src/dcs/DiscoExportInterface.h`
- `src/dcs/DiscoExportInterface.cpp`
- `src/dcs/DiscoCommandTable.h`
- `src/dcs/DiscoCommandTable.cpp`
- `data/F4E_CommandTable.json`
- `dcs_plugin/DiscoExport.lua` (see Part 2)
- `dcs_plugin/DiscoArguments.lua` (see Part 2)
- `dcs_plugin/Export_lua_snippet.lua`
- `INSTALL.md`

### Files Modified
- `CMakeLists.txt` — remove old sources, add new sources, add install rules
- `src/application.h` / `.cpp` — swap DCSBIOSInterface for DiscoExportInterface
- `src/ui_event_queue.h` — rename/add event types
- `src/ui/MainFrame.h` / `.cpp` — update event handlers
- `src/ui/DiscoConnectionPanel.h` / `.cpp` — new event bindings, updated labels
- `src/ui/DiscoDebugPanel.h` / `.cpp` — rename AppendDCSBIOS, update labels
- All files found in Phase 0 audit search

### Files Unchanged
- All ASR/TTS audio subsystem files
- All mode logic files
- All theme/color files
- `DiscoModePanel.*`
- `DiscoSoundPanel.*`

---

*End of Migration Plan Part 1*
*See `DISCO_EXPORTLUA_PLUGIN_REFERENCE.md` for the complete Lua plugin implementation.*
