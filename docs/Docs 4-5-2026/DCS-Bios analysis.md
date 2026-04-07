# DCS-BIOS Analysis Report

**Date:** April 5, 2026  
**Purpose:** Deep technical investigation of DCS-BIOS Lua code to understand exactly how cockpit controls work and identify why Disco's CLICK commands may be failing

---

## Executive Summary

This document provides a comprehensive analysis of how DCS-BIOS interacts with DCS World cockpit devices. The investigation confirms that the device ID (27) and command ID (3003) used by Disco are correct for the F-4E's Master Arm switch. However, the analysis reveals several critical technical details that may explain the command failures.

---

## 1. DCS-BIOS Architecture Overview

### 1.1 Export Chain Pattern

DCS-BIOS uses a standard Lua export chaining pattern in `Export.lua`:

```lua
dofile(lfs.writedir() .. [[Scripts\DCS-BIOS\BIOS.lua]])
dofile(lfs.writedir() .. "Scripts\\Disco\\DiscoExport.lua")
```

The order matters: DCS-BIOS loads first, then Disco. Both capture the previous `LuaExport*` globals and call them at the end of their own hooks, ensuring coexistence.

### 1.2 Core Components

| Component | File | Purpose |
|-----------|------|---------|
| BIOSStateMachine | `lib/BIOSStateMachine.lua` | Main state machine that orchestrates export/import |
| Module | `lib/modules/Module.lua` | Base class defining all control types |
| F-4E Module | `lib/modules/aircraft_modules/F-4E.lua` | Aircraft-specific control definitions |
| Protocol | `lib/Protocol.lua` | Module registration and aircraft-to-module mapping |
| ConnectionManager | `lib/ConnectionManager.lua` | Manages UDP/TCP connections |
| UDPServer/TCPServer | `lib/io/UDPServer.lua`, `TCPServer.lua` | Network I/O |

### 1.3 Export Hooks

DCS-BIOS registers four Lua export functions:

```lua
-- BIOS.lua lines 129-183
LuaExportStart    -- Initializes connections and state machine
LuaExportStop     -- Shuts down connections
LuaExportBeforeNextFrame  -- Receives input from network (processInputLine)
LuaExportAfterNextFrame   -- Steps the export and sends telemetry
```

---

## 2. How DCS-BIOS Receives and Processes Commands

### 2.1 Input Processing Flow

When Disco sends `"CLICK 27 3003 1.0000\n"` to port 7780, DCS-BIOS processes it **differently** than Disco's own handler. The key insight is:

**DCS-BIOS does NOT use the CLICK protocol.** Instead, DCS-BIOS uses its own text-based protocol with command identifiers.

### 2.2 The BIOSStateMachine Input Processor

From `BIOSStateMachine.lua` lines 50-66:

```lua
function BIOSStateMachine:processInputLine(line)
    local cmd, args = line:match("^([^ ]+) (.*)")
    
    if cmd then
        for _, module in ipairs(self.active_modules) do
            local processor = module.inputProcessors[cmd]
            if processor then
                local success, err = pcall(processor, args)
                -- ...
            end
        end
    end
end
```

The input processor looks for a command matching a control **identifier** (e.g., `"PLT_WPN_MASTER_ARM"`), not a numeric device/command pair.

### 2.3 What Commands Does DCS-BIOS Expect?

DCS-BIOS expects commands like:
- `"PLT_WPN_MASTER_ARM 1"` — set to position 1 (ARM)
- `"PLT_WPN_MASTER_ARM 0"` — set to position 0 (SAFE)
- `"PLT_WPN_MASTER_ARM TOGGLE"` — toggle current position
- `"PLT_WPN_MASTER_ARM INC"` — increment position
- `"PLT_WPN_MASTER_ARM DEC"` — decrement position

### 2.4 How Module Defines Input Processors

From `Module.lua` lines 1121-1153 (the `defineTumb` function used by `defineToggleSwitch`):

```lua
self:addInputProcessor(identifier, function(state)
    local value = GetDevice(0):get_argument_value(arg_number)
    local n = tonumber(string.format("%.0f", (value - limits[1]) / step))
    local new_n = n
    
    if state == "INC" then
        new_n = Module.cap(n + 1, 0, last_n, cycle)
        GetDevice(device_id):performClickableAction(command, limits[1] + step * new_n)
    elseif state == "DEC" then
        new_n = Module.cap(n - 1, 0, last_n, cycle)
        GetDevice(device_id):performClickableAction(command, limits[1] + step * new_n)
    elseif state == "TOGGLE" then
        if n == 0 then new_n = 1
        elseif n == 1 then new_n = 0
        end
        GetDevice(device_id):performClickableAction(command, limits[1] + step * new_n)
    else
        -- Direct numeric state like "0" or "1"
        n = tonumber(string.format("%.0f", tonumber(state)))
        if n == nil then return end
        GetDevice(device_id):performClickableAction(command, limits[1] + step * Module.cap(n, 0, last_n, cycle))
    end
end)
```

**Critical Finding:** For a toggle switch with limits `{0,1}` and step `1`:
- Sending `"0"` calls `performClickableAction(command, 0.0)`
- Sending `"1"` calls `performClickableAction(command, 1.0)`

---

## 3. F-4E Specific Control Definitions

### 3.1 Master Arm Switch Definition

From `F-4E.lua` line 898:

```lua
F_4E:defineToggleSwitch("PLT_WPN_MASTER_ARM", WEAPONS_DEVICE_ID, 3003, 247, PILOT_WEAPONS, "PILOT Master Arm switch")
```

Where:
- `WEAPONS_DEVICE_ID = 27` (line 832)
- Command ID = `3003`
- Argument number = `247` (the draw arg showing switch position)

### 3.2 How defineToggleSwitch Works

From `Module.lua` lines 616-636:

```lua
function Module:defineToggleSwitch(identifier, device_id, command, arg_number, category, description, attributes)
    return self:defineToggleSwitchManualRange(identifier, device_id, command, arg_number, { 0, 1 }, category, description, attributes)
end

function Module:defineToggleSwitchManualRange(identifier, device_id, command, arg_number, limits, category, description, attributes)
    assert_min_max(limits, "limits")
    local step = limits[2] - limits[1]  -- step = 1 for {0,1}
    local control = self:defineTumb(identifier, device_id, command, arg_number, step, limits, nil, false, category, description, attributes)
    return control
end
```

So for the Master Arm switch:
- `device_id` = 27
- `command` = 3003
- `limits` = {0, 1}
- `step` = 1
- `arg_number` = 247

---

## 4. How Cockpit Devices Work in DCS

### 4.1 GetDevice() Function

DCS provides a global `GetDevice(device_id)` function that returns a **CockpitDevice** userdata object. This object has methods:

| Method | Purpose |
|--------|---------|
| `get_argument_value(arg_number)` | Read current value of an argument |
| `set_argument_value(arg_number, value)` | Write value to an argument |
| `performClickableAction(command_id, value)` | Execute a clickable action |
| `set_frequency(hz)` | For radios |
| `update_arguments()` | Refresh argument values |

### 4.2 performClickableAction Semantics

From the Module code analysis, `performClickableAction(command, value)`:
- `command` — numeric command ID (e.g., 3003)
- `value` — the action value (typically 0.0 to 1.0 for switches)

For a 2-position toggle switch:
- `value = 0.0` moves to position 0 (SAFE/OFF)
- `value = 1.0` moves to position 1 (ARM/ON)

### 4.3 Device Initialization Timing

The `GetDevice(device_id)` can return `nil` if:
1. The cockpit hasn't fully loaded
2. The device ID doesn't exist for the current aircraft
3. The aircraft is still initializing

From the F-4E analysis, device 27 (WEAPONS) exists and is used by many controls, so it should be available once the cockpit is loaded.

---

## 5. Disco's CLICK Protocol vs. DCS-BIOS Protocol

### 5.1 Disco's CLICK Command Format

Disco sends: `"CLICK 27 3003 1.0000\n"`

Parsed in `DiscoExport.lua` lines 708-736:
```lua
if cmd == "CLICK" then
    local devId, cmdId, value = data:match("^CLICK%s+(%d+)%s+(%d+)%s+([%d%.%-%+]+)")
    if devId and cmdId and value then
        local dev = GetDevice(dId)
        if dev and type(dev) == "userdata" then
            dev:performClickableAction(cId, val)
        else
            -- queue for retry
        end
    end
end
```

### 5.2 Why This Works (Technical Analysis)

The Disco CLICK handler **directly calls** the same DCS method that DCS-BIOS uses internally:
```lua
GetDevice(27):performClickableAction(3003, 1.0)
```

This bypasses the DCS-BIOS input processor entirely and directly interacts with the DCS cockpit device API.

### 5.3 Port Configuration

| Component | Port | Direction |
|-----------|------|-----------|
| Disco receives telemetry | 7779 | DCS → Disco |
| Disco sends commands | 7780 | Disco → DCS |
| DCS-BIOS Input | 7777 (default) | External → DCS |
| DCS-BIOS Output | 7778 (default) | DCS → External |

Disco uses port 7780 which is **different** from DCS-BIOS default ports, so there is no conflict.

---

## 6. Root Cause Analysis: Why Commands May Fail

### 6.1 Identified Potential Issues

| # | Issue | Evidence | Likelihood |
|---|-------|---------|------------|
| 1 | Device not ready (timing) | Retry queue added, but no logs show commands arriving | Medium |
| 2 | Wrong value range | DCS-BIOS sends `limits[1] + step * n` = 0 or 1, not 1.0 float | Low |
| 3 | UDP not reaching Lua | No "CLICK received" or "queued" logs in dcs.log | High |
| 4 | C++ not sending | Disco.exe may not be calling SendClick | Medium |
| 5 | Port mismatch | Config shows 7780, code shows 7780 — matches | Low |

### 6.2 The Critical Missing Data Point

**No evidence exists that the CLICK command is reaching the Lua script.** The failure analysis states:
> "Log entries were **not observed** (no queued or retry messages)"

This strongly suggests either:
1. The UDP packet never arrives at port 7780, or
2. The `udp_in` socket in DiscoExport.lua is not being created properly

### 6.3 Debugging Recommendations

1. **Verify UDP socket initialization** — Check dcs.log for:
   ```
   UDP recv socket bound OK on *:7780
   ```

2. **Add C++ side logging** — Log in `DiscoExportInterface::SendClick()` before the `sendto()` call to confirm the C++ side is executing.

3. **Test with netcat** — Send a raw CLICK command from outside:
   ```
   echo "CLICK 27 3003 1.0000" | nc -u 127.0.0.1 7780
   ```

4. **Check DCS-BIOS logs** — If DCS-BIOS fails to load, it may affect the entire export chain.

---

## 7. Comparison: DCS-BIOS vs. Disco CLICK

### 7.1 DCS-BIOS Path

```
External App (e.g., arduino) 
    → sends "PLT_WPN_MASTER_ARM 1" 
    → port 7777 
    → BIOSStateMachine:processInputLine() 
    → module.inputProcessors["PLT_WPN_MASTER_ARM"]() 
    → GetDevice(27):performClickableAction(3003, 1.0)
```

### 7.2 Disco CLICK Path

```
Disco.exe 
    → sends "CLICK 27 3003 1.0000" 
    → port 7780 
    → DiscoExport.lua:processCommand() 
    → GetDevice(27):performClickableAction(3003, 1.0)
```

Both paths ultimately call the same DCS function. The issue is not the API call itself but whether the command reaches that point.

---

## 8. Technical Reference

### 8.1 F-4E Weapons Device Controls (Partial)

From `F-4E.lua` lines 832-940:

| Control | Device ID | Command | Arg | Description |
|---------|-----------|---------|-----|-------------|
| PLT_WPN_MASTER_ARM | 27 | 3003 | 247 | Master Arm switch |
| PLT_WPN_FUZE_ARM | 27 | 3047 | 1221 | Arm Fuze |
| PLT_WPN_GUN_ARM | 27 | 3004 | 249 | Arm/Disarm Gun |
| PLT_WPN_DELIVERY_MODE | 27 | 3010 | 272 | Delivery Mode selector |
| WSO_WRCS_DRAG_COEFFICIENT | 27 | 3024 | 331 | Drag Coefficient |

### 8.2 Key Lua Functions

| Function | Source | Purpose |
|----------|--------|---------|
| `GetDevice(id)` | DCS Global | Get cockpit device handle |
| `dev:performClickableAction(cmd, val)` | CockpitDevice | Execute click action |
| `dev:get_argument_value(arg)` | CockpitDevice | Read draw argument |
| `LoGetModelTime()` | DCS Global | Get simulation time |
| `socket.udp()` | LuaSocket | Create UDP socket |

---

## 9. Conclusions

1. **The device ID (27) and command ID (3003) are correct** for the F-4E Master Arm switch per DCS-BIOS F-4E.lua line 898.

2. **The value format is correct** — sending 1.0 should move the switch to ARM position (the toggle switch uses limits {0,1}, so value 1.0 = position 1 = ARM).

3. **The core API call is identical** between DCS-BIOS and Disco — both call `GetDevice(27):performClickableAction(3003, 1.0)`.

4. **The most likely failure point is command delivery** — the CLICK command is not reaching the Lua script, or the UDP socket isn't receiving it.

5. **Immediate next step**: Verify UDP connectivity with a simple sender test and add logging at both C++ and Lua boundaries to isolate exactly where the command fails.

---

**Report prepared by:** opencode (AI assistant)  
**Location:** `C:\Users\conbe\DevProjects\repos\Disco\docs\Docs 4-5-2026\DCS-Bios analysis.md`