# Disco DCS Communication — UDP Transport Plan

**Date:** April 1, 2026
**Goal:** Replace Named Pipe transport with non-blocking UDP, using DCS's built-in LuaSocket.
**Principle:** Lua is a dumb pipe. All intelligence stays in Disco's C++ code.

---

## 1. Architecture

```
DCS World (Lua)                         Disco (C++)
    │                                        │
    │  UDP send → 127.0.0.1:7779             │
    │  ──────────────────────────────►       │  DiscoExportInterface receive socket
    │  (JSON telemetry packet, 20Hz)         │  bound to port 7779
    │                                        │
    │  UDP recv ← 127.0.0.1:7780             │
    │  ◄──────────────────────────────       │  DiscoExportInterface send socket
    │  (command text, as-needed)             │  sends to port 7780
```

DCS-BIOS uses ports 7778/5010. Disco uses 7779/7780. No port conflicts.
Both can coexist via the Lua hook chaining pattern.

---

## 2. How DCS Calls Lua — The Hook System

DCS calls four global functions on every simulation frame:

| Hook | When | Purpose |
|------|------|---------|
| `LuaExportStart()` | Mission load | Initialize sockets |
| `LuaExportStop()` | Mission exit | Close sockets |
| `LuaExportBeforeNextFrame()` | Before physics | Drain inbound commands |
| `LuaExportAfterNextFrame()` | After physics | Send outbound telemetry |

### Chaining for Coexistence

DCS-BIOS and other tools (Tacview, Helios) use a chaining pattern so multiple
export scripts can run simultaneously. Disco must also chain.

**Pattern:** Capture previous globals before replacing them, call at end.

```lua
-- Capture at load time
local PrevExport = {}
PrevExport.LuaExportStart = LuaExportStart
PrevExport.LuaExportStop = LuaExportStop
PrevExport.LuaExportBeforeNextFrame = LuaExportBeforeNextFrame
PrevExport.LuaExportAfterNextFrame = LuaExportAfterNextFrame

-- In each hook, call previous at end
function LuaExportStart()
    -- Disco init...
    if PrevExport.LuaExportStart then
        pcall(PrevExport.LuaExportStart)
    end
end
```

**Export.lua installation:** Append Disco's dofile to whatever the user already has.

```lua
-- Existing content (DCS-BIOS, Tacview, etc.) stays untouched
-- Disco appends:
dofile(lfs.writedir() .. [[Scripts\Disco\DiscoExport.lua]])
```

---

## 3. Key Insight: DCS Ships LuaSocket Built-In

DCS World includes `lua-socket.dll` in `bin-mt/`. The dcs.log confirms:

```
2026-04-02 03:53:14.065 INFO    EDCORE (Main): Loaded C:/Program Files/Eagle Dynamics/DCS World/bin-mt/lua-socket.dll
```

DCS-BIOS uses it with one line: `local socket = require("socket")`

No external DLLs to bundle. No architecture matching. No path gymnastics.
The `package.cpath` additions are vestigial fallback — `require("socket")` resolves
to DCS's built-in library automatically.

---

## 4. Lua Side — DiscoExport.lua

### 4.1 Module Loading & Configuration

```lua
-- Chaining: capture previous exports
local PrevExport = {}
PrevExport.LuaExportStart = LuaExportStart
PrevExport.LuaExportStop = LuaExportStop
PrevExport.LuaExportBeforeNextFrame = LuaExportBeforeNextFrame
PrevExport.LuaExportAfterNextFrame = LuaExportAfterNextFrame

-- Load DCS's built-in socket library
local socket = require("socket")

-- Configuration
local DISCO_OUT_HOST = "127.0.0.1"
local DISCO_OUT_PORT = 7779      -- Disco listens here for telemetry
local DISCO_IN_PORT  = 7780      -- Disco sends commands here
local SEND_INTERVAL  = 0.05      -- 20Hz telemetry rate
local MAX_CMDS_PER_FRAME = 10    -- drain limit per frame

-- Global state
local udp_out = nil
local udp_in  = nil
local last_send_time = 0
```

### 4.2 Socket Lifecycle

```lua
function LuaExportStart()
    -- Outbound: "connect" UDP to Disco's listen port
    local ok, err = pcall(function()
        udp_out = socket.udp()
        udp_out:settimeout(0)
        udp_out:setpeername(DISCO_OUT_HOST, DISCO_OUT_PORT)
    end)
    if not ok then
        log.write('Disco', log.ERROR, 'UDP send init failed: ' .. tostring(err))
    end

    -- Inbound: bind UDP to receive commands from Disco
    ok, err = pcall(function()
        udp_in = socket.udp()
        udp_in:settimeout(0)
        udp_in:setsockname("127.0.0.1", DISCO_IN_PORT)
    end)
    if not ok then
        log.write('Disco', log.ERROR, 'UDP recv init failed: ' .. tostring(err))
    end

    log.write('Disco', log.INFO, 'UDP transport initialized')

    -- Chain to previous export
    if PrevExport.LuaExportStart then
        pcall(PrevExport.LuaExportStart)
    end
end

function LuaExportStop()
    if udp_out then pcall(function() udp_out:close() end) end
    if udp_in  then pcall(function() udp_in:close()  end) end

    if PrevExport.LuaExportStop then
        pcall(PrevExport.LuaExportStop)
    end
end
```

### 4.3 Telemetry Send

```lua
function LuaExportAfterNextFrame()
    if not udp_out then
        if PrevExport.LuaExportAfterNextFrame then
            pcall(PrevExport.LuaExportAfterNextFrame)
        end
        return
    end

    -- Rate limit
    local now = LoGetModelTime()
    if (now - last_send_time) < SEND_INTERVAL then
        if PrevExport.LuaExportAfterNextFrame then
            pcall(PrevExport.LuaExportAfterNextFrame)
        end
        return
    end
    last_send_time = now

    -- Build and send JSON telemetry packet
    local packet = buildTelemetryPacket()
    if packet then
        pcall(function() udp_out:send(packet) end)
    end

    -- Chain
    if PrevExport.LuaExportAfterNextFrame then
        pcall(PrevExport.LuaExportAfterNextFrame)
    end
end
```

`buildTelemetryPacket()` collects raw DCS data and packages as JSON.
Same format as current DiscoExport.lua — sections: flight, nav, engine,
mech, weapons, warnings, position, args, contacts.
This function is unchanged from the current implementation.

### 4.4 Command Receive

```lua
function LuaExportBeforeNextFrame()
    if not udp_in then
        if PrevExport.LuaExportBeforeNextFrame then
            pcall(PrevExport.LuaExportBeforeNextFrame)
        end
        return
    end

    -- Non-blocking receive loop
    for i = 1, MAX_CMDS_PER_FRAME do
        local data, err = udp_in:receive()
        if not data then
            break  -- no more data
        end
        pcall(function() processCommand(data) end)
    end

    -- Chain
    if PrevExport.LuaExportBeforeNextFrame then
        pcall(PrevExport.LuaExportBeforeNextFrame)
    end
end
```

`processCommand()` parses and executes commands. Same format as current:
- `CLICK <deviceId> <cmdId> <value>` → `GetDevice(n):performClickableAction()`
- `SETCMD <cmdId> <value>` → `LoSetCommand()`
- `SETARG <argNum> <value>` → `GetDevice(0):set_argument_value()`
- `RADIO <devId> <freqHz>` → radio frequency set
- `PING` → no-op

Unchanged from current implementation.

### 4.5 Design Properties

| Property | Value |
|----------|-------|
| Dependencies | DCS's built-in `lua-socket.dll` only |
| Blocking | Zero — `settimeout(0)` on both sockets |
| Error handling | Every socket op wrapped in `pcall` |
| Rate | 20Hz telemetry send |
| Coexistence | Chaining pattern preserves other export scripts |
| Aircraft-specific | None — same code runs for all aircraft |
| Wire format | JSON telemetry in, command text out |

---

## 5. C++ Side — DiscoExportInterface Changes

### 5.1 Transport: UDP Only

Remove Named Pipe server/client code. Make UDP the sole transport.

**Current:** `TransportMode` enum with `NamedPipe` and `UDP`.
**New:** UDP only. Remove enum.

### 5.2 Receive Side (DCS → Disco)

- Listen on UDP port 7779
- `DiscoExportInterface::ReceiveThreadFunc()` already handles this
- `ParsePacket()` already parses the JSON format — no changes needed
- Remove `StartNamedPipeListening()` and `NamedPipeReceiveThreadFunc()`

### 5.3 Send Side (Disco → DCS)

- Send via UDP to 127.0.0.1:7780
- `DiscoExportInterface::SendClick()` already has UDP path
- Remove Named Pipe send branch

### 5.4 Header Changes

- Remove `TransportMode` enum
- Remove Named Pipe handle members (`m_recvPipeHandle`, `m_sendPipeHandle`)
- Remove Named Pipe method declarations
- Keep UDP members: `m_receiveSocket`, `m_sendSocket`, `m_sendPort`, `m_receivePort`

### 5.5 Application Initialization

In `src/core/application.cpp`:
- Remove `dcs.transport` config option
- Always initialize in UDP mode
- Keep port configuration from `config.json`

### 5.6 Config

`data/config/config.json` keeps:
```json
"dcs": {
    "host": "127.0.0.1",
    "export_port": 7779,
    "command_port": 7780
}
```

Remove `dcs.transport` field (or set to "udp" permanently).

---

## 6. Files Changed

| File | Action |
|------|--------|
| `dcs_scripts/Disco/DiscoExport.lua` | **Rewrite** — replace NamedPipe with UDP + add chaining |
| `dcs_scripts/Disco/NamedPipe.lua` | **Delete** |
| `src/dcs/DiscoExportInterface.h` | **Modify** — remove Named Pipe types/methods |
| `src/dcs/DiscoExportInterface.cpp` | **Modify** — remove Named Pipe server/client, keep UDP |
| `src/core/application.cpp` | **Modify** — remove transport mode logic |
| `data/config/config.json` | **Minor** — remove transport field |
| `DiscoInstaller/` | **Modify** — update Export.lua append logic, remove NamedPipe copy |

---

## 7. Implementation Order

1. **Lua side** — Rewrite DiscoExport.lua with UDP + chaining
2. **C++ side** — Remove Named Pipe code, make UDP primary
3. **Config** — Clean up transport settings
4. **Installer** — Update Export.lua append logic
5. **Tests** — Verify all 114 tests pass
6. **Cleanup** — Delete NamedPipe.lua, remove dead code

---

## 8. What This Plan Does NOT Cover

- LuaSocket bundling (not needed — DCS ships it)
- DCS-BIOS integration (Disco runs alongside it, independent)
- Aircraft-specific Lua code (all handled by Disco's C++)
- Multicast (Disco uses unicast to localhost)
- TCP (Disco uses UDP only)
