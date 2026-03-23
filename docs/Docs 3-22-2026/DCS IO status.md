# DCS IO Status Report

**Date:** March 22, 2026  
**Author:** Claude Code  
**Purpose:** Analyze the DCS World integration implementation against functional requirements

---

## Executive Summary

Disco has a functional DCS World integration framework with two parallel implementations. The primary system (`DiscoExportInterface`) uses a modern JSON-based protocol through a Lua plugin, while the legacy system (`DCSManager`/`DCSConnection`) uses the older DCS-BIOS binary protocol. The primary implementation is working and can receive telemetry and send commands, but significant gaps exist in weapon systems, WSO/RIO support, and advanced features.

---

## Architecture Overview

### Two Parallel Implementations

**1. Modern System (Primary - Active)**
- `src/dcs/DiscoExportInterface.h/cpp` - Main DCS communication class
- `dcs_scripts/Disco/DiscoExport.lua` - DCS-side Lua plugin
- Ports: 7779 (receive telemetry), 7780 (send commands)
- Protocol: JSON over UDP

**2. Legacy System (Standby/Inactive)**
- `src/dcs/dcs_connection.h/cpp`
- `src/dcs/dcs_manager.h/cpp`
- `src/dcs/dcs_state.h/cpp`
- Ports: 7778 (send), 5010 (receive) - per config.json
- Protocol: Binary DCS-BIOS

The legacy system appears to be superseded by the modern system but remains in the codebase for compatibility and testing purposes.

---

## Fully Implemented Features

### 1. Telemetry Reception (DCS → Disco)

**Status:** Implemented and Working

The `DiscoExportInterface` receives a JSON telemetry packet each frame from `DiscoExport.lua`:

```
{
  "t": 1234.567,      // modelTime
  "ac": "F-4E-45MC",  // aircraft type
  "ias": 150.5,       // indicated airspeed (m/s)
  "tas": 155.2,       // true airspeed (m/s)
  "mach": 0.45,       // mach number
  "alt": 3000.0,      // altitude MSL (m)
  "agl": 500.0,       // altitude AGL (m)
  "vs": 5.0,          // vertical speed (m/s)
  "hdg": 1.57,        // heading (radians)
  "aoa": 0.08,        // angle of attack (radians)
  "gx": 0.0, "gy": 0.0, "gz": 1.0,  // G-forces
  "fi": 3500.0, "fe": 0.0,           // fuel internal/external (kg)
  "rpmL": 85.0, "rpmR": 84.5,        // engine RPM
  "args": {"123": 0.5, "456": 1.0}   // optional cockpit arguments
}
```

**OwnshipState** struct captures all flight data with proper unit handling (SI internally, converted for display).

### 2. Command Sending (Disco → DCS)

**Status:** Implemented and Working

Commands sent via `SendClick()` in format:
```
CLICK <deviceId> <cmdId> <value>\n
```

The Lua plugin executes `device:performClickableAction(cmdId, value)` on the specified device.

### 3. Connection Management

**Status:** Implemented

- Heartbeat monitoring with configurable timeout (default 2000ms)
- Automatic disconnection detection
- Connection callbacks for UI/event integration
- Thread-safe state access

### 4. Cockpit Argument Monitoring

**Status:** Infrastructure Ready, Data Missing

`DiscoExportInterface` supports registering callbacks for cockpit argument changes:
- Frame-by-frame diff detection (>0.01 threshold)
- Callback registration/unregistration
- Support for pilot and WSO arguments

**Gap:** All argument numbers in `DiscoArguments.lua` are placeholders (???). Real numbers need to be discovered via Witchcraft.

### 5. Command Table System

**Status:** Implemented

`DiscoCommandTable` loads `F4E_CommandTable.json` containing:
- Named actions mapped to device/cmdId/value triplets
- Examples: GEAR_DOWN, FLAPS_FULL, MASTER_ARM_ARM, RWR_HANDOFF
- Device ID documentation (20=GearAndHook, 25=ControlSurfaces, 27=Weapons, 67=RWR, 69=ExteriorLights)

**F-4E Controls Implemented:**
- Landing gear (up/down)
- Arresting hook (up/down)
- Flaps (up/half/full)
- Speed brake (in/out/hold)
- Master arm (safe/arm)
- RWR controls (pilot and WSO) - all buttons
- Navigation lights (off/dim/bright)
- Canopy (open/close)
- Landing lights, position lights, taxi lights

### 6. Intent Resolution Pipeline

**Status:** Implemented

`IntentPipeline` routes voice commands:
1. Pattern matching via `PhraseResolver`
2. Intent dispatch to appropriate handler

**Supported Intent Types:**
- `DirectControl` - Execute cockpit commands
- `RunSequence` - Execute multi-step sequences
- `StartChecklist` - Begin interactive checklist
- `QueryState` - Request telemetry information
- `AbortChecklist` - Cancel active checklist

### 7. Direct Control Mode

**Status:** Implemented and Functional

`DirectControlMode` handles voice commands:
1. Validates command via aircraft module
2. Looks up action in command table
3. Sends `SendClick()` calls to DCS
4. Generates varied natural language responses

### 8. Sequence System

**Status:** Implemented

`SequenceRunner` executes multi-step automation sequences:
- JSON-defined steps with pre/post delays
- Optional spoken prompts between steps
- Sequence condition checking (address-based)
- Abort capability

**Example:** `f4e_rig_for_landing.json` includes flaps, hook, master arm, radar, lights

### 9. Checklist System

**Status:** Implemented

`ChecklistManager` provides interactive read-and-acknowledge:
- Structured checklist items from JSON
- Response detection ("check", "set", "done")
- Step advancement and abort
- Preamble and confirmation messages

**F-4E Checklists Available:**
- Complete master checklist (1693 lines) covering:
  - Before Start
  - Engine Start
  - After Start
  - Takeoff
  - Climb (Fence In)
  - Descent (Fence Out)
  - Landing
  - Carrier Landing
  - After Landing
  - Shutdown
  - Air Refueling
  - Various weapon employment procedures (AIM-7, AIM-9, rockets, bombs, AGM-65 Maverick, AGM-12 Bullpup, AGM-45 Shrike)

### 10. Information Mode

**Status:** Implemented

`InformationMode` handles telemetry queries:
- Fuel state (internal/external, with low fuel warning)
- Airspeed (IAS in knots, Mach number)
- Altitude (MSL, AGL with radar alt when low)
- Heading (magnetic, zero-padded)
- Vertical speed (feet per minute, descriptive)
- G-force (with high-G warning)
- Engine status (RPM for both engines)
- Aircraft type
- Comprehensive status report

---

## Partially Implemented Features

### 1. Weapon Systems Control

**Status:** Partial

**What's Implemented:**
- Master Arm switch (safe/arm)

**What's Missing:**
- Weapon selection commands (Sparrow, Sidewinder, Maverick, bombs)
- Weapon station selection
- Ripple quantity/interval settings
- Gun selection and firing
- Weapon pickle/fire commands
- Weapons panels (dogfight, CCW, etc.)

**Requirements Coverage:** Modes 1, 2, 5, 6 all reference weapons (AIM-7, AIM-9, AIM-54, AGM-65, bombs, gun). Only Master Arm is wired.

### 2. Radar Control

**Status:** Partial/Placeholder

**What's Implemented:**
- Sequence step references RADAR_OPERATE control

**What's Missing:**
- Actual radar control commands (standby/active, mode selection)
- Radar range setting
- TWS/Pulse Doppler mode selection
- AWG-9 controls (F-14) or AN/APQ-100 controls (F-4E)
- Radar display controls

### 3. WSO/RIO Systems (F-14 Backseat)

**Status:** Partial

**What's Implemented:**
- WSO RWR controls defined in command table
- RIO radar operations in checklist content

**What's Missing:**
- TACAN tuning commands
- Phoenix/Sparrow control from backseat
- AWG-9 mode controls
- RIO weapon selection
- Jester AI integration (referenced in requirements)
- Data link controls

### 4. F-14 Tomcat Support

**Status:** Minimal/Incomplete

**What's Implemented:**
- F-14 intents file structure exists (`f14_intents.json`)
- F-14 sequence files referenced

**What's Missing:**
- F-14 command table with actual device/cmdId mappings
- Phoenix/AIM-54 commands
- AWG-9 radar commands
- LANTIRN controls
- Carrier-specific sequences (DLAND, etc.)

### 5. RWR Argument Monitoring

**Status:** Infrastructure Ready, Data Missing

**Gap:** `DiscoArguments.lua` contains only placeholder argument numbers (???). The following need discovery:
- rwr_launch (missile launch indicator)
- rwr_activity (SAM guidance received)
- rwr_handoff
- rwr_unknown
- rwr_power
- rwr_search, rwr_priority, rwr_open, rwr_low_alt
- gear_handle, flap_handle, speedbrake
- master_arm position

The DEBUG_DUMP command exists to facilitate discovery but requires real flight testing.

### 6. Throttle Control

**Status:** Placeholder Only

**What's Defined:**
- Throttle control in pattern matcher
- Engine start checklist references throttles

**What's Missing:**
- Actual throttle command in F4E_CommandTable.json
- Throttle position commands (idle, military, afterburner)

### 7. Educational/Training Mode

**Status:** Infrastructure Present, Content Limited

**Requirements:** Mode 4 requires step-by-step instructional guidance for procedures like "How do I fire a Maverick?"

**Current Status:**
- Pattern matcher has "training" intent type
- Checklist content exists with procedure steps
- No dedicated training mode implementation
- No procedure-specific tutorials beyond checklist content

---

## Not Implemented Features

### 1. WSO/RIO Task Automation (Mode 6)

**Requirements:** "Lock that bandit", "Engage target with Sparrow", "Hit that house with a Maverick"

**Status:** Not implemented

No automation sequences for:
- Target lock acquisition
- Missile employment sequences
- Ground target designation
- Radar scan patterns

### 2. Banter Mode (Mode 8)

**Requirements:** Context-aware, mission-relevant, semi-humorous, non-intrusive banter

**Status:** Not implemented

No banter system:
- No banter pool/data
- No context-aware banter generation
- No mission-relevant commentary

### 3. Multi-Crew Role Simulation

**Requirements:** WSO/RIO voice manipulation (Mode 5, 6)

**Status:** Not implemented

Only RWR controls are defined for WSO seat. No:
- Jester AI companion
- WSO command routing
- Multi-crew coordination logic

### 4. Configuration Persistence

**Status:** Not implemented

No mechanism to:
- Save user preferences
- Persist learned argument numbers
- Store aircraft-specific settings

### 5. Aircraft Detection/Routing

**Status:** Basic/Placeholder

Current `GetCurrentAircraft()` uses hardcoded address checks (0x1000=F-4E, 0x2000=F-14) which are placeholders. Should use actual DCS-BIOS module metadata.

---

## Data Architecture Issues

### Mismatch Between Command Table and Intents

`F4E_CommandTable.json` uses action names like:
- GEAR_DOWN, FLAPS_FULL, MASTER_ARM_ARM

`f4e_intents.json` references controls like:
- GEAR_LEVER, FLAP_SWITCH, MASTER_ARM_SW

`DirectControlMode` builds action names as `{CONTROL}_{POSITION}` which works for the pattern GEAR_LEVER_DOWN but requires exact matching.

**Issue:** Inconsistent naming between layers requires careful mapping.

### Two Control Definition Systems

1. `data/controls/f4e_controls.json` - Uses hex addresses (0x1000, 0x1010) - legacy
2. `F4E_CommandTable.json` - Uses device/cmdId/value - current

The hex address system appears unused by the current implementation.

---

## Configuration Issues

### Port Mismatch

`config.json`:
- `dcs.send_port`: 7778
- `dcs.receive_port`: 5010

`DiscoExportInterface` (application.cpp):
- `recvPort`: 7779
- `sendPort`: 7780

`DiscoExport.lua`:
- OUT port: 7779 (DCS sends to Disco)
- IN port: 7780 (Disco sends to DCS)

The application expects 7779/7780 but config.json specifies 7778/5010. This appears to be a legacy mismatch - the modern system hardcodes the correct ports.

---

## Issues and Gaps Summary

| Feature Area | Status | Priority |
|-------------|--------|----------|
| Telemetry reception | Working | - |
| Command sending | Working | - |
| Connection management | Working | - |
| Basic flight controls (gear, flaps, lights) | Working | - |
| Master arm | Working | - |
| RWR controls | Defined | Low |
| Checklists | Working | - |
| Information queries | Working | - |
| Sequences | Working | - |
| Weapon selection/employment | Missing | High |
| Radar control | Missing | High |
| Throttle control | Missing | Medium |
| F-14 support | Minimal | Medium |
| WSO/RIO systems | Minimal | Medium |
| RWR argument monitoring | Data needed | Medium |
| Educational mode | Missing | Low |
| Banter mode | Missing | Low |
| Jester AI | Missing | Low |

---

## Recommendations

1. **Immediate Priority:** Complete RWR argument discovery using DEBUG_DUMP and flight testing
2. **High Priority:** Add weapon system controls to command table (Master Arm is insufficient for Modes 1, 2, 6)
3. **High Priority:** Implement radar control commands
4. **Medium Priority:** Complete F-14 command table with Phoenix/AWG-9 controls
5. **Medium Priority:** Fix configuration port inconsistencies
6. **Low Priority:** Banter mode, educational mode, Jester AI

---

## Conclusion

The DCS IO foundation is solid and functional for basic aircraft control. The telemetry system, command routing, and voice pipeline are well-architected. However, the system is incomplete for the full functional requirements, particularly around weapon systems, radar control, and F-14 Tomcat support. The data layer (command tables, intents) is largely F-4E focused with minimal F-14 coverage.

**Overall Implementation: ~40-50% of functional requirements met**
- Core infrastructure: Complete
- Basic controls: ~80% for F-4E
- Weapons: ~5%
- F-14: ~10%
- Advanced features (banter, Jester, training): 0%
