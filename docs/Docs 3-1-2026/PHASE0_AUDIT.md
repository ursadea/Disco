# Disco — DCS-BIOS Migration: Phase 0 Audit
**Date:** March 2026  
**Branch:** dcsconnection  
**Status:** COMPLETE — No code changed in this phase

---

## Step 0.1 — DCS-BIOS Usage Inventory

Every occurrence of DCS-BIOS identifiers found in source files before Phase 1:

| File | Line(s) | What |
|---|---|---|
| `src/dcs/DCSBIOSInterface.h` | ALL | Class definition — **DELETED in Phase 1** |
| `src/dcs/DCSBIOSInterface.cpp` | ALL | Implementation — **DELETED in Phase 1** |
| `src/core/application.h` | 20, 67, 121 | Forward decl, accessor, member |
| `src/core/application.cpp` | ~260–370 | `InitializeDCS()`, `InitializeSequencing()`, `InitializeIntentPipeline()`, `ShutdownSubsystems()` |
| `src/conversation/IntentPipeline.h` | 14, 37, 57 | Forward decl, constructor param, member |
| `src/conversation/IntentPipeline.cpp` | 8, 28–35, 161–172 | Include, constructor, `HandleDirectControl()` fallback |
| `src/modes/direct_control_mode.h` | 11, 21, 37 | Forward decl, constructor param, member |
| `src/modes/direct_control_mode.cpp` | 2, 10, 92–107 | Include, constructor, `SendControl()` call |
| `src/sequencing/SequenceRunner.h` | 14, 31, 62 | Forward decl, constructor param, member |
| `src/sequencing/SequenceRunner.cpp` | 5, 19–22, 148–164 | Include, constructor, condition check, `SendControl()` |
| `src/ui/DiscoConnectionPanel.cpp` | 78, 111 | Label "DCS-BIOS Connection", "UDP Port: 7778" |
| `src/ui/DiscoDebugPanel.h` | 25 | `AppendDCSBIOS()` method |
| `src/ui/DiscoDebugPanel.cpp` | 56, 120 | "DCS-BIOS Code" label, `AppendDCSBIOS()` impl |
| `src/ui/MainFrame.cpp` | 248 | `m_debugPanel->AppendDCSBIOS()` call |
| `src/ui/ui_event_queue.h` | 25, 50 | `BIOS_DEBUG_LINE` enum value, `BiosDebugLine()` factory |
| `src/ui/ui_event_queue.cpp` | 65–70 | `BiosDebugLine()` factory impl |
| `src/ui/DebugPanel.h` | 21, 23, 29, 43, 48 | `OnBIOSMessage()`, `AppendBiosLine()`, `m_biosStream`, `MAX_BIOS_LINES`, `TrimBiosStream()` |
| `src/ui/DebugPanel.cpp` | 19, 101–130 | "DCS-BIOS Stream:" label, `OnBIOSMessage()`, `AppendBiosLine()`, `TrimBiosStream()` |
| `src/ui/disco_ui_state.h` | 92–93, 107 | `bios_stream` deque, `MAX_BIOS_LINES`, `AddBIOSMessage()` |
| `src/ui/disco_ui_state.cpp` | 12–16 | `AddBIOSMessage()` impl |
| `CMakeLists.txt` | 255, 264 | `DCSBIOSInterface.cpp` and `.h` in source lists |

---

## Step 0.2 — UIEventType Enum (Before Phase 1)

```cpp
enum class UIEventType {
    TRANSCRIPT_UPDATE,
    STATUS_UPDATE,
    CHECKLIST_UPDATE,
    SEQUENCE_UPDATE,
    DCS_CONNECTION_CHANGE,
    ASR_CONFIDENCE,
    INTENT_RESOLVED,
    BIOS_DEBUG_LINE,      // <-- renamed to COMMAND_SENT in Phase 1
    LATENCY_UPDATE,
    TTS_STATE_UPDATE
};
```

---

## Step 0.3 — DCSBIOSInterface Public API (Before Deletion)

| Method | Used by | Replacement (Phase 3+) |
|---|---|---|
| `Initialize(exportAddr, exportPort, importAddr, importPort)` | `application.cpp::InitializeDCS()` | `DiscoExportInterface::StartListening(7779, "127.0.0.1", 7780)` |
| `Shutdown()` | `application.cpp::ShutdownSubsystems()` | `DiscoExportInterface::Stop()` |
| `IsConnected()` | `application.cpp::InitializeIntentPipeline()` | `DiscoExportInterface::IsConnected()` |
| `GetAircraftName()` | `application.cpp::InitializeIntentPipeline()` | `OwnshipState::aircraftType` from JSON |
| `SendControl(controlId, value)` | `direct_control_mode.cpp`, `IntentPipeline.cpp` (fallback) | `DiscoExportInterface::SendClick(deviceId, cmdId, value)` |
| `GetIntegerValue(address)` | `SequenceRunner.cpp` (condition check) | `DiscoExportInterface::GetArgumentValue(argNum)` |
| `RegisterAddressCallback(address, cb)` | `application.cpp::InitializeDCS()` | `DiscoExportInterface::RegisterArgument(argNum, name, cb)` |

---

## Step 0.4 — Aircraft Name Read Path (Before Phase 1)

```
DCS-BIOS binary frame arrives on UDP multicast 239.255.50.10:5010
  -> DCSBIOSInterface::ReceiverThread()
    -> DCSBIOSInterface::ProcessFrame()
      -> DCSBIOSInterface::MaybeUpdateAircraftName() [address 0x0000]
        -> aircraftName_ string updated
          -> DCSBIOSInterface::UpdateConnectionStatus(true)
            -> UIEvent::DCSConnectionChange posted to UIEventQueue
              -> MainFrame handles DCS_CONNECTION_CHANGE
                -> DiscoConnectionPanel::SetAircraftName(str)
                  -> m_aircraftLabel->SetLabel(str)

Aircraft name callback in application.cpp:
  dcsBios_->RegisterAddressCallback(0x0000, [this](...) {
      std::string ac = dcsBios_->GetAircraftName();
      intentPipeline_->LoadAircraftIntents(ac);
  });
```

**Phase 4 replacement path:**
```
DiscoExportInterface receives JSON packet {"ac":"F-4E",...}
  -> ParsePacket() -> OwnshipState.aircraftType = "F-4E"
    -> EVT_EXPORT_OWNSHIP_UPDATE posted
      -> Application::OnOwnshipUpdate()
        -> IntentPipeline::LoadAircraftIntents("F-4E")
        -> UIEvent::DCSConnectionChange posted
          -> DiscoConnectionPanel::m_aircraftLabel->SetLabel("F-4E")
```

---

## Step 0.5 — Connection Light Logic (Before Phase 1)

**Trigger:** `DCSBIOSInterface::UpdateConnectionStatus(bool connected)` was
called when:
- First valid binary frame received → `connected = true`
- Socket error or explicit shutdown → `connected = false`

**UI path:**
```
UpdateConnectionStatus(connected)
  -> UIEvent::DCSConnectionChange(connected) pushed to UIEventQueue
    -> MainFrame::DispatchUIEvent() handles DCS_CONNECTION_CHANGE
      -> DiscoConnectionPanel::SetConnected(connected)
        -> m_statusLight->SetConnected(connected)
        -> m_statusLabel->SetLabel(connected ? "Connected" : "Not Connected")
```

**Phase 4 replacement:**  
Connected = received a valid JSON packet from `DiscoExport.lua` within the
last 2 seconds (heartbeat timeout in `DiscoExportInterface::CheckHeartbeat()`).

---

## Summary

- **18 source locations** affected across 14 files
- **2 files deleted:** `DCSBIOSInterface.h`, `DCSBIOSInterface.cpp`
- **Zero third-party library files** affected
- **Zero test files** needed changes (tests already used mocks)
- All changes localised to the DCS integration layer — voice, modes,
  sequencing logic, and all UI panels above the connection layer are unaffected

Phase 0 complete. Proceeding to Phase 1.
