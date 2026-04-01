# Disco Lua Bridge — Technical Design Document

**Version:** 1.0  
**Date:** 2026-03-31  
**Purpose:** Provide a complete implementation specification for the custom DCS World native Lua bridge that connects the Disco Flight Assistant C++ core to the DCS simulation engine.

---

## 1. Overview & Guiding Principles

The Lua bridge is the **thin I/O pipe** between DCS World and the Disco Core. It performs no intent recognition, no sequencing, and no AI logic. Its only jobs are:

1. Receive JSON command payloads from the Disco Core and execute them as cockpit actions inside DCS.
2. Read aircraft telemetry and switch states from DCS and stream them to the Disco Core.
3. Detect the player's aircraft on mission load and report it to the Disco Core.

All intelligence lives in the C++ Disco Core. The bridge is kept deliberately simple so that adding a new aircraft module never requires touching the Lua side.

---

## 2. File Placement & Activation

### Primary Script

```
%USERPROFILE%\Saved Games\DCS\Scripts\Export.lua
```

DCS World automatically loads this file at mission start. If the user already has an `Export.lua` (e.g., for SRS or other tools), the Disco bridge must be **appended** to it rather than replacing it, using the standard dofile-based chaining convention:

```lua
-- Existing Export.lua might already contain:
-- local lfs = require('lfs')
-- dofile(lfs.writedir() .. 'Scripts/SRS-Export.lua')

-- Append Disco at the end:
local DiscoExportPath = lfs.writedir() .. 'Scripts/DiscoExport.lua'
if lfs.attributes(DiscoExportPath) then
    dofile(DiscoExportPath)
end
```

### Bridge Script Location

```
%USERPROFILE%\Saved Games\DCS\Scripts\DiscoExport.lua
```

This is the file the implementation agent writes in full. The installer (DiscoInstaller subproject) is responsible for patching `Export.lua` to call it.

---

## 3. Network Architecture

The bridge uses **bidirectional UDP with non-blocking sockets** on localhost only. UDP is mandatory because all Lua in DCS runs on the main simulation thread — any blocking call will drop framerates.

| Direction | Protocol | DCS Side | Disco Core Side | Purpose |
|-----------|----------|----------|-----------------|---------|
| Disco → DCS | UDP | Listen on `127.0.0.1:7779` | Send to `127.0.0.1:7779` | Command execution |
| DCS → Disco | UDP | Send to `127.0.0.1:7780` | Listen on `127.0.0.1:7780` | State telemetry |

> **Port rationale:** 7780 is the standard DCS-BIOS outbound port. Using the same port here means the existing `DiscoExportInterface` UDP listener in the C++ core requires no changes. Port 7779 is the new inbound command channel. These ports must be configurable via a Lua-side config table (see Section 5).

> **Compatibility note:** The existing C++ `DiscoExportInterface` already uses a CLICK wire protocol over named pipes + UDP. The new Lua bridge **replaces** the DCS-BIOS dependency entirely. The C++ side's `DiscoExportInterface` will need to be updated to speak the JSON protocol defined in Section 6. The Lua bridge does **not** need to emulate the old CLICK protocol.

---

## 4. The Four Export Hooks

DCS calls these four global functions automatically. The bridge must implement all four. If the user's existing `Export.lua` already defines any of these, the bridge must **chain** them rather than overwrite them.

The chaining pattern for each hook is:

```lua
local _prevHook = LuaExportStart  -- capture whatever existed before dofile()
LuaExportStart = function()
    if _prevHook then _prevHook() end
    Disco_ExportStart()
end
```

Apply the same pattern for all four hooks.

### 4.1 `LuaExportStart()`

**Execution:** Once, when the mission loads.

**Responsibilities:**

1. Require `socket` from LuaSocket.
2. Create and bind the inbound UDP socket (command receiver) on `127.0.0.1:7779`.
3. Set the inbound socket to non-blocking: `cmdSocket:settimeout(0)`.
4. Create the outbound UDP socket (state sender) and point it at `127.0.0.1:7780`.
5. Read `LoGetSelfData()` to get the player's aircraft name.
6. Send an **INIT packet** to the Disco Core containing the aircraft name.
7. Initialize frame counters and state cache tables.
8. Log startup to a local log file.

**INIT Packet Format (outbound):**

```json
{
  "type": "INIT",
  "aircraft": "F-4E-45MC",
  "dcs_version": "2.9.x"
}
```

The aircraft name from `LoGetSelfData().Name` must be sent verbatim. The Disco Core uses this to load the matching profile (e.g., `F4E_profile.json`).

### 4.2 `LuaExportBeforeNextFrame()`

**Execution:** Every frame, before physics calculations.

**Responsibilities:**

1. Call `cmdSocket:receive()` in a loop to drain all pending command packets (multiple commands may have queued between frames).
2. For each received datagram, attempt to JSON-decode it.
3. Validate the decoded payload (must be an array of command objects).
4. For each command object, call `GetDevice(cmd.device):performClickableAction(cmd.action, cmd.val)`.
5. If a command carries a `delay_ms` field, push it onto a deferred queue rather than executing immediately (see Section 7).
6. On any error, log to file and send an ERROR packet to the Disco Core. **Never crash or block.**

**Critical:** The receive loop must break after draining all available datagrams (when `receive()` returns `nil`). It must not loop indefinitely.

### 4.3 `LuaExportAfterNextFrame()`

**Execution:** Every frame, after physics calculations.

**Responsibilities:**

1. Increment the frame counter.
2. If frame counter % `TELEMETRY_INTERVAL` (default: 12, ~2 Hz at 24 fps) equals zero, collect and send a STATE packet.
3. Process any deferred commands whose `delay_ms` has elapsed.

**State collection calls:**

```lua
local selfData  = LoGetSelfData()
local altitude  = LoGetAltitude()
local ias       = LoGetIndicatedAirSpeed()
local mach      = LoGetMachNumber()
local vs        = LoGetVerticalVelocity()
local accel     = LoGetAccelerationUnits()
local fuel      = LoGetFuelMass()
```

Switch state reads (using `GetDevice(id):get_argument_value(arg)`) are specified per-aircraft in a Lua-side argument map table (see Section 5). The bridge iterates this map and includes only the switches for the current aircraft.

### 4.4 `LuaExportStop()`

**Execution:** Once, when the mission ends or DCS exits.

**Responsibilities:**

1. Send a **STOP packet** to the Disco Core.
2. Close both UDP sockets.
3. Flush and close the log file.

**STOP Packet Format:**

```json
{ "type": "STOP" }
```

---

## 5. Configuration Block

At the top of `DiscoExport.lua`, define a configuration table. **Do not hardcode values deeper in the script.**

```lua
local DiscoConfig = {
    core_host      = "127.0.0.1",
    core_port      = 7780,   -- Disco Core listens here (state in)
    listen_port    = 7779,   -- Bridge listens here (commands in)
    telemetry_hz   = 2,      -- Target state update rate
    log_enabled    = true,
    log_path       = lfs.writedir() .. "Logs/DiscoExport.log",

    -- Per-aircraft argument maps for switch state reads.
    -- Key: aircraft name string from LoGetSelfData().Name
    -- Value: table of { label, device_id, arg_number }
    aircraft_args = {
        ["F-4E-45MC"] = {
            { label = "master_arm",   device = 14, arg = 408 },
            { label = "gear_lever",   device = 6,  arg = 39  },
            { label = "flaps",        device = 6,  arg = 52  },
            { label = "hook",         device = 6,  arg = 188 },
            { label = "speed_brake",  device = 6,  arg = 369 },
            -- Extend this list as more controls are mapped.
        },
        ["F-14A-135-GR"] = {
            -- Populate when F-14 module is implemented.
        },
    }
}
```

> **Implementation note:** The device IDs and argument numbers in `aircraft_args` must be verified against the DCS module's clickabledata.lua. For the F-4E the reference data is already in `f-4e_disco_controls.json`. The agent building the bridge should cross-reference that file to populate the initial arg map.

---

## 6. Wire Protocol (JSON Packets)

All packets in both directions are newline-terminated JSON datagrams encoded as UTF-8.

### 6.1 Inbound — Command Packet (Disco Core → Bridge)

A single UDP datagram may contain either a single command object or an array of commands (for sequences).

**Single command:**
```json
{ "device": 14, "action": 3001, "val": 1.0 }
```

**Sequence batch:**
```json
[
  { "device": 14, "action": 3001, "val": 1.0 },
  { "device": 6,  "action": 4001, "val": 0.5, "delay_ms": 50 },
  { "device": 6,  "action": 4002, "val": 1.0, "delay_ms": 200 }
]
```

**Fields:**

| Field | Type | Required | Description |
|-------|------|----------|-------------|
| `device` | integer | yes | DCS device ID passed to `GetDevice()` |
| `action` | integer | yes | Command ID passed to `performClickableAction()` |
| `val` | float | yes | Value passed to `performClickableAction()` |
| `delay_ms` | integer | no | Milliseconds to wait before executing. 0 or absent = immediate. |

### 6.2 Outbound — State Packet (Bridge → Disco Core)

```json
{
  "type": "STATE",
  "aircraft": "F-4E-45MC",
  "ts": 1234567890.123,
  "telemetry": {
    "alt_msl_m":   3048.0,
    "alt_agl_m":   2900.0,
    "ias_ms":      180.5,
    "mach":        0.54,
    "hdg_rad":     1.309,
    "vs_ms":      -1.2,
    "gz":          1.05,
    "fuel_kg":     3200.0,
    "rpm_left":    89.5,
    "rpm_right":   90.1
  },
  "switches": {
    "master_arm":  1.0,
    "gear_lever":  1.0,
    "flaps":       0.5,
    "hook":        0.0,
    "speed_brake": 0.0
  }
}
```

**Notes:**
- `ts` is `socket.gettime()` (seconds since epoch, fractional).
- `switches` contains only the arguments defined in `DiscoConfig.aircraft_args` for the current aircraft.
- The Disco Core must tolerate missing keys in `switches` (the map will grow over time).

### 6.3 Outbound — INIT Packet

```json
{ "type": "INIT", "aircraft": "F-4E-45MC" }
```

### 6.4 Outbound — ERROR Packet

```json
{
  "type": "ERROR",
  "code": "BAD_JSON",
  "detail": "Expected array or object at position 0"
}
```

**Error codes:**

| Code | Meaning |
|------|---------|
| `BAD_JSON` | Received datagram could not be decoded |
| `BAD_DEVICE` | `GetDevice()` returned nil |
| `BAD_ACTION` | `performClickableAction` threw an error |
| `SOCKET_ERR` | UDP socket failure |

### 6.5 Outbound — STOP Packet

```json
{ "type": "STOP" }
```

---

## 7. Deferred Command Queue

Multi-step sequences from the Disco Core arrive either as batched JSON arrays with `delay_ms` fields, or as a series of individual packets sent by the C++ SequenceRunner.

The bridge must support both. For the `delay_ms` path:

1. On receipt, iterate the command array.
2. Commands with `delay_ms == 0` or absent: execute immediately in `LuaExportBeforeNextFrame`.
3. Commands with `delay_ms > 0`: store in a Lua table:
   ```lua
   { execute_at = socket.gettime() + (cmd.delay_ms / 1000.0),
     device = cmd.device, action = cmd.action, val = cmd.val }
   ```
4. In `LuaExportAfterNextFrame`, iterate the deferred queue and execute any entries where `socket.gettime() >= execute_at`. Remove executed entries.

**Queue size limit:** 64 pending entries. If exceeded, log a warning and discard the oldest. This prevents memory growth from a misbehaving Disco Core.

---

## 8. Logging

Write to a rolling text log at `DiscoConfig.log_path`. Rotate (truncate) at startup. Use a single `Disco_Log(level, msg)` helper:

```
[2026-03-31 14:22:01] [INFO]  DiscoExport loaded. Aircraft: F-4E-45MC
[2026-03-31 14:22:01] [INFO]  Sockets open. CMD:7779 STATE:7780
[2026-03-31 14:22:05] [DEBUG] CMD rx: device=14 action=3001 val=1.0
[2026-03-31 14:22:05] [DEBUG] State tx: alt=3048m ias=180m/s
[2026-03-31 14:22:10] [ERROR] BAD_JSON: datagram truncated
[2026-03-31 14:30:00] [INFO]  LuaExportStop called. Sockets closed.
```

Log levels: `INFO`, `DEBUG`, `WARN`, `ERROR`. In release builds `DEBUG` should be disabled via `DiscoConfig.log_enabled`.

---

## 9. Error Handling & Safety Rules

These rules are non-negotiable. A crash in the Lua bridge kills the simulation session.

1. **Wrap every socket call in `pcall`.** If a socket call fails, log the error and skip the frame — do not propagate.
2. **Wrap every `GetDevice()` call in `pcall`.** An invalid device ID will throw. On failure, send an ERROR packet.
3. **Never trust inbound data.** Validate that `device`, `action`, and `val` exist and are the correct types before calling any DCS API.
4. **Detect nil from `LoGetSelfData()`.** During replay or spectator modes this may return nil. Guard every telemetry read.
5. **Do not use `require` inside the frame hooks.** All module loading happens in `LuaExportStart`.

---

## 10. Integration with the Existing C++ `DiscoExportInterface`

The existing `DiscoExportInterface` in `src/dcs/` currently speaks:
- **Outbound (to DCS):** `CLICK <deviceId> <cmdId> <value>\n` over named pipes.
- **Inbound (from DCS):** DCS-BIOS UDP multicast on port 7780.

### Required C++ Changes

The Lua bridge replaces both of these transports. The `DiscoExportInterface` must be updated to:

1. **Command sending:** Serialize command payloads to the JSON format in Section 6.1 and send them as UDP datagrams to `127.0.0.1:7779` instead of writing to a named pipe.
2. **State receiving:** Parse the new JSON STATE packets arriving on port 7780 into the existing `OwnshipState` struct. The field mapping is:

| JSON field | `OwnshipState` member |
|---|---|
| `telemetry.alt_msl_m` | `alt_msl` |
| `telemetry.alt_agl_m` | `alt_agl` |
| `telemetry.ias_ms` | `ias_ms` |
| `telemetry.mach` | `mach` |
| `telemetry.hdg_rad` | `hdg_rad` |
| `telemetry.vs_ms` | `vs_ms` |
| `telemetry.gz` | `gz` |
| `telemetry.fuel_kg` | `fuel_int_kg` (sum with ext if available) |
| `switches.*` | New map: `std::unordered_map<std::string, float> switch_states` |

3. **Aircraft detection:** On receiving an INIT packet, call the existing aircraft module loader with `packet["aircraft"]` to trigger profile loading (currently this happens via `LoGetSelfData().Name` detection on the Lua side — the C++ side should now be the authoritative listener).
4. **STOP handling:** On receiving a STOP packet, transition the Disco Core to a disconnected/standby state.

---

## 11. Compatibility Checklist for Installer

The DiscoInstaller subproject must perform the following steps:

- [ ] Copy `DiscoExport.lua` to `%USERPROFILE%\Saved Games\DCS\Scripts\`
- [ ] Check if `Export.lua` exists in the same directory.
  - If not: create it with just the `dofile` call.
  - If yes: check if the Disco dofile line is already present. If not, append it.
- [ ] Write a default `DiscoExportConfig.lua` alongside the bridge for user-overridable port and log settings.
- [ ] On uninstall: remove the dofile line from `Export.lua` and delete `DiscoExport.lua`. Do not delete `Export.lua` itself.

---

## 12. Module Expansion Path (Aircraft Onboarding)

Adding a new aircraft (e.g., F-14) requires **no changes to the Lua bridge code**. The only Lua-side change is adding an entry to `DiscoConfig.aircraft_args` for the new aircraft name. All device IDs and argument numbers come from the DCS module's `clickabledata.lua` and the Disco reference JSON.

On the C++ side, a new aircraft profile JSON (e.g., `F14_profile.json`) is all that is needed. When the INIT packet arrives with `"aircraft": "F-14A-135-GR"`, the Disco Core loads the correct profile automatically.

---

## 13. File Summary

| File | Location | Author | Purpose |
|------|----------|--------|---------|
| `DiscoExport.lua` | `Saved Games\DCS\Scripts\` | This design | The bridge implementation |
| `Export.lua` | `Saved Games\DCS\Scripts\` | Installer patches | DCS hook entry point |
| `DiscoExportConfig.lua` (optional) | Same dir | User / installer | Port and log overrides |

---

## 14. Implementation Checklist for the Coding Agent

Use this as a task list when writing `DiscoExport.lua`:

- [ ] Config table at top with all values from Section 5
- [ ] `Disco_Log(level, msg)` helper writing to `DiscoConfig.log_path`
- [ ] JSON encode/decode (use a minimal bundled Lua JSON library, e.g., `json.lua` by rxi; include it in the repo and `dofile` it at the top of the bridge)
- [ ] `Disco_ExportStart()`: open sockets, detect aircraft, send INIT
- [ ] `Disco_ExportBeforeNextFrame()`: drain command socket, validate, execute or defer
- [ ] `Disco_ExportAfterNextFrame()`: frame counter, telemetry collection, state send, deferred queue drain
- [ ] `Disco_ExportStop()`: send STOP, close sockets, close log
- [ ] Hook chaining wrappers for all four `LuaExport*` globals
- [ ] `pcall` around every DCS API call
- [ ] Deferred queue with 64-entry cap
- [ ] ERROR packet sends for all failure paths
- [ ] Validate that `GetDevice()` does not return nil before `performClickableAction`
- [ ] Guard `LoGetSelfData()` for nil (spectator/replay safety)
- [ ] `DiscoConfig.aircraft_args` populated for F-4E using values from `f-4e_disco_controls.json`

---

*End of Document*
