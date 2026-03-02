# Disco Flight Assistant — Export.lua Plugin Implementation Reference
## Part 2 of 2: Complete Lua Plugin Specification and Implementation

**Version:** 1.0  
**Date:** March 2026  
**For:** Agentic AI coding assistant  
**Companion document:** `DISCO_EXPORTLUA_MIGRATION_PLAN.md` (Part 1)

---

## Overview

This document specifies the complete implementation of the two Lua files that run inside DCS World and bridge the simulation to Disco.exe. These files replace DCS-BIOS entirely for Disco's purposes.

**Files defined in this document:**

| File | Deployed Location | Purpose |
|---|---|---|
| `DiscoExport.lua` | `Saved Games\DCS\Scripts\Disco\DiscoExport.lua` | Main plugin: data export, command receive |
| `DiscoArguments.lua` | `Saved Games\DCS\Scripts\Disco\DiscoArguments.lua` | Argument monitoring table |

**Transport:**
- **Disco outbound (DCS → Disco.exe):** UDP to `127.0.0.1:7779`, JSON, one packet per frame
- **Disco inbound (Disco.exe → DCS):** UDP from `127.0.0.1:7780`, plain text commands

---

## Section 1 — DiscoExport.lua: Complete Implementation

```lua
-- =============================================================================
-- Disco Flight Assistant — DCS Export Plugin
-- Version: 1.0
-- Deploy to: Saved Games\DCS\Scripts\Disco\DiscoExport.lua
-- DO NOT EDIT arguments here — edit DiscoArguments.lua
--
-- Transport:
--   OUT (DCS→Disco): UDP 127.0.0.1:7779 — JSON per frame
--   IN  (Disco→DCS): UDP 0.0.0.0:7780 — text commands
-- =============================================================================

local DISCO_VERSION       = "1.0"
local DISCO_OUT_HOST      = "127.0.0.1"
local DISCO_OUT_PORT      = 7779
local DISCO_IN_PORT       = 7780
local DISCO_SEND_INTERVAL = 0.05   -- seconds between packets (20 Hz cap)
                                   -- set to 0 to send every frame

-- State
local outSocket    = nil
local inSocket     = nil
local lastSendTime = 0
local lastArgValues = {}   -- [argNum] = float, last exported value
local frameCount   = 0

-- =============================================================================
-- SECTION 1.1 — Initialization
-- =============================================================================

function LuaExportStart()
    -- Load LuaSocket
    local lfs = require("lfs")
    package.path  = package.path  .. ";" .. lfs.currentdir() .. "/LuaSocket/?.lua"
    package.cpath = package.cpath .. ";" .. lfs.currentdir() .. "/LuaSocket/?.dll"
    local socket = require("socket")

    -- Outbound UDP socket (DCS → Disco)
    outSocket = socket.udp()
    outSocket:settimeout(0)
    local ok, err = outSocket:setpeername(DISCO_OUT_HOST, DISCO_OUT_PORT)
    if not ok then
        log.write("DISCO", log.ERROR, "Failed to connect outbound socket: " .. tostring(err))
        outSocket = nil
    end

    -- Inbound UDP socket (Disco → DCS, for click commands)
    inSocket = socket.udp()
    inSocket:settimeout(0)
    local ok2, err2 = inSocket:setsockname("127.0.0.1", DISCO_IN_PORT)
    if not ok2 then
        log.write("DISCO", log.WARNING, "Failed to bind inbound socket on port "
            .. DISCO_IN_PORT .. ": " .. tostring(err2)
            .. " (command sending will be unavailable)")
        inSocket = nil
    end

    -- Load argument monitoring table from DiscoArguments.lua
    local argPath = lfs.writedir() .. "Scripts\\Disco\\DiscoArguments.lua"
    local argOk, argErr = pcall(dofile, argPath)
    if not argOk then
        log.write("DISCO", log.WARNING, "DiscoArguments.lua not found or error: "
            .. tostring(argErr)
            .. " (argument monitoring disabled)")
        -- Initialize empty table so the rest of the code does not crash
        if DISCO_MONITORED_ARGS == nil then
            DISCO_MONITORED_ARGS = {}
        end
    end

    -- Pre-populate lastArgValues with current cockpit state so we don't
    -- send a flood of "changed" arguments on the very first frame
    local ok3, err3 = pcall(function()
        local dev0 = GetDevice(0)
        if dev0 and type(dev0) == "userdata" then
            for argNum, _ in pairs(DISCO_MONITORED_ARGS) do
                local v = dev0:get_argument_value(argNum)
                lastArgValues[argNum] = v or 0.0
            end
        end
    end)
    if not ok3 then
        log.write("DISCO", log.WARNING, "Argument pre-population failed: " .. tostring(err3))
    end

    log.write("DISCO", log.INFO, "Disco Export Plugin v" .. DISCO_VERSION .. " started.")
    log.write("DISCO", log.INFO, "Sending to " .. DISCO_OUT_HOST .. ":" .. DISCO_OUT_PORT)
end

-- =============================================================================
-- SECTION 1.2 — Per-Frame Data Export
-- =============================================================================

function LuaExportAfterNextFrame()
    if outSocket == nil then return end

    frameCount = frameCount + 1

    -- Rate limiting: skip this frame if we sent recently
    local now = LoGetModelTime() or 0
    if DISCO_SEND_INTERVAL > 0 and (now - lastSendTime) < DISCO_SEND_INTERVAL then
        return
    end
    lastSendTime = now

    -- Build JSON packet
    local packet = buildPacket(now)
    if packet then
        local ok, err = outSocket:send(packet)
        if not ok and err ~= "timeout" then
            log.write("DISCO", log.WARNING, "Send error: " .. tostring(err))
        end
    end
end

-- =============================================================================
-- SECTION 1.3 — Incoming Command Processing
-- =============================================================================

function LuaExportBeforeNextFrame()
    if inSocket == nil then return end

    -- Non-blocking receive — process all pending commands
    local iterations = 0
    repeat
        local data, err = inSocket:receive()
        if data then
            processCommand(data)
        end
        iterations = iterations + 1
    until data == nil or iterations > 10   -- max 10 commands per frame
end

-- =============================================================================
-- SECTION 1.4 — Shutdown
-- =============================================================================

function LuaExportStop()
    if outSocket then
        outSocket:close()
        outSocket = nil
    end
    if inSocket then
        inSocket:close()
        inSocket = nil
    end
    log.write("DISCO", log.INFO, "Disco Export Plugin stopped.")
end

-- =============================================================================
-- SECTION 2 — Packet Builder
-- =============================================================================

-- Returns a JSON string for the current frame, or nil on error.
function buildPacket(modelTime)
    local ok, result = pcall(function()

        -- 2.1 Flight data via Lo* functions
        local ias   = LoGetIndicatedAirSpeed()
        local tas   = LoGetTrueAirSpeed()
        local mach  = LoGetMachNumber()
        local alt   = LoGetAltitudeAboveSeaLevel()
        local agl   = LoGetAltitudeAboveGroundLevel()
        local vs    = LoGetVerticalVelocity()
        local hdg   = LoGetMagneticYaw()
        local aoa   = LoGetAngleOfAttack()
        local accel = LoGetAccelerationUnits()

        local eng   = LoGetEngineInfo()
        local fuelInt, fuelExt, rpmL, rpmR = 0, 0, 0, 0
        if eng then
            fuelInt = eng.fuel_internal  or 0
            fuelExt = eng.fuel_external  or 0
            rpmL    = eng.RPM.left       or 0
            rpmR    = eng.RPM.right      or 0
        end

        -- 2.2 Aircraft type name
        -- LoGetSelfData() returns a table with .Name (pilot name, not useful) and
        -- .Type which is the unit type string. Alternatively, use the AircraftName
        -- field from LoGetObjectById or LoGetPilotName for the module name.
        -- The cleanest source for F-4E type identification:
        local acType = ""
        local selfData = LoGetSelfData()
        if selfData and selfData.Name then
            -- selfData.Name is the unit name in the mission editor, not the aircraft type.
            -- For the module type, use the global aircraft identification:
            acType = selfData.Name or ""
        end

        -- More reliable: use the exported type from LoGetWorldObjects if available,
        -- or fall back to reading it from mission info.
        -- IMPLEMENTATION NOTE: LoGetSelfData() returns a table whose exact structure
        -- depends on the DCS version. The coding agent should test and determine
        -- which field contains the aircraft type string (e.g., "F-4E") for the
        -- Heatblur F-4E module. Common fields: .Type, .typeName, .Name.
        -- Logging the entire selfData table on first frame is the fastest way
        -- to discover the correct field name. See DiscoDebugArguments() below.

        -- 2.3 Argument delta collection
        local changedArgs = {}
        local dev0 = GetDevice(0)
        if dev0 and type(dev0) == "userdata" then
            for argNum, _ in pairs(DISCO_MONITORED_ARGS) do
                local currentVal = dev0:get_argument_value(argNum) or 0.0
                local lastVal    = lastArgValues[argNum] or 0.0
                if math.abs(currentVal - lastVal) > 0.005 then
                    changedArgs[tostring(argNum)] = currentVal
                    lastArgValues[argNum] = currentVal
                end
            end
        end

        -- 2.4 Build JSON string manually (no JSON library in DCS Lua)
        -- Format is compact and fixed-schema.
        local argsJSON = buildArgsJSON(changedArgs)

        local gx = accel and accel.x or 0
        local gy = accel and accel.y or 0
        local gz = accel and accel.z or 0

        local json = string.format(
            '{"t":%.3f,"ac":"%s","ias":%.2f,"tas":%.2f,"mach":%.4f,' ..
            '"alt":%.1f,"agl":%.1f,"vs":%.2f,"hdg":%.5f,"aoa":%.4f,' ..
            '"gx":%.3f,"gy":%.3f,"gz":%.3f,' ..
            '"fi":%.1f,"fe":%.1f,"rpmL":%.2f,"rpmR":%.2f%s}',
            modelTime,
            escapeJSON(acType),
            ias  or 0,
            tas  or 0,
            mach or 0,
            alt  or 0,
            agl  or 0,
            vs   or 0,
            hdg  or 0,
            aoa  or 0,
            gx, gy, gz,
            fuelInt, fuelExt, rpmL, rpmR,
            argsJSON
        )

        return json
    end)

    if ok then
        return result
    else
        log.write("DISCO", log.WARNING, "buildPacket error: " .. tostring(result))
        return nil
    end
end

-- Builds the JSON fragment for changed arguments, e.g. ',"args":{"156":1.0,"234":0.5}'
-- Returns empty string if no changes.
function buildArgsJSON(changedArgs)
    local hasAny = false
    for _ in pairs(changedArgs) do hasAny = true; break end
    if not hasAny then return "" end

    local parts = {}
    for k, v in pairs(changedArgs) do
        table.insert(parts, '"' .. k .. '":' .. string.format("%.4f", v))
    end
    return ',"args":{' .. table.concat(parts, ",") .. "}"
end

-- Minimal JSON string escaping (handles characters common in DCS unit names)
function escapeJSON(str)
    if str == nil then return "" end
    str = tostring(str)
    str = str:gsub('\\', '\\\\')
    str = str:gsub('"', '\\"')
    str = str:gsub('\n', '\\n')
    str = str:gsub('\r', '\\r')
    str = str:gsub('\t', '\\t')
    return str
end

-- =============================================================================
-- SECTION 3 — Command Processing
-- =============================================================================

-- Command format from Disco.exe: "CLICK <deviceId> <cmdId> <value>\n"
-- Example: "CLICK 3 3011 1.0000\n" → GetDevice(3):performClickableAction(3011, 1.0)
--
-- Additional command types (extensible):
-- "PING\n" → replies with "PONG\n" (future: for latency measurement)
-- "ARGS_RELOAD\n" → reloads DiscoArguments.lua without restarting DCS

function processCommand(data)
    if data == nil or #data == 0 then return end

    -- Strip trailing whitespace / newlines
    data = data:match("^%s*(.-)%s*$")

    local cmd = data:match("^(%S+)")
    if cmd == nil then return end

    if cmd == "CLICK" then
        local devId, cmdId, value = data:match("^CLICK%s+(%d+)%s+(%d+)%s+([%d%.%-]+)")
        if devId and cmdId and value then
            local ok, err = pcall(function()
                local dev = GetDevice(tonumber(devId))
                if dev and type(dev) == "userdata" then
                    dev:performClickableAction(tonumber(cmdId), tonumber(value))
                else
                    log.write("DISCO", log.WARNING,
                        "CLICK: GetDevice(" .. devId .. ") returned nil or invalid")
                end
            end)
            if not ok then
                log.write("DISCO", log.WARNING, "CLICK command error: " .. tostring(err))
            end
        else
            log.write("DISCO", log.WARNING, "Malformed CLICK command: " .. data)
        end

    elseif cmd == "ARGS_RELOAD" then
        -- Hot-reload argument table (useful after Witchcraft discovery session)
        local lfs = require("lfs")
        local argPath = lfs.writedir() .. "Scripts\\Disco\\DiscoArguments.lua"
        local ok, err = pcall(dofile, argPath)
        if ok then
            log.write("DISCO", log.INFO, "DiscoArguments.lua reloaded successfully.")
            -- Re-populate lastArgValues for new arguments
            local dev0 = GetDevice(0)
            if dev0 and type(dev0) == "userdata" then
                for argNum, _ in pairs(DISCO_MONITORED_ARGS) do
                    if lastArgValues[argNum] == nil then
                        lastArgValues[argNum] = dev0:get_argument_value(argNum) or 0.0
                    end
                end
            end
        else
            log.write("DISCO", log.ERROR, "ARGS_RELOAD failed: " .. tostring(err))
        end

    elseif cmd == "DEBUG_DUMP" then
        -- Dump current state of all monitored arguments to dcs.log for debugging
        discoDebugDump()

    elseif cmd == "PING" then
        -- No-op for now; future: send PONG response
        return
    end
end

-- =============================================================================
-- SECTION 4 — Debug Utilities
-- =============================================================================

-- Dumps the complete LoGetSelfData() table to dcs.log.
-- Used to discover the aircraft type field name.
-- Trigger from Disco.exe by sending "DEBUG_DUMP\n" once.
function discoDebugDump()
    log.write("DISCO", log.INFO, "=== DISCO DEBUG DUMP ===")

    -- Dump LoGetSelfData
    local sd = LoGetSelfData()
    if sd then
        for k, v in pairs(sd) do
            log.write("DISCO", log.INFO, "SelfData." .. tostring(k) .. " = " .. tostring(v))
        end
    else
        log.write("DISCO", log.INFO, "LoGetSelfData() returned nil")
    end

    -- Dump all non-zero argument values from device 0
    log.write("DISCO", log.INFO, "--- Device 0 non-zero arguments ---")
    local dev0 = GetDevice(0)
    if dev0 and type(dev0) == "userdata" then
        for i = 0, 999 do
            local v = dev0:get_argument_value(i)
            if v and math.abs(v) > 0.001 then
                log.write("DISCO", log.INFO, "  arg[" .. i .. "] = " .. string.format("%.4f", v))
            end
        end
    end

    -- Dump monitored argument current values
    log.write("DISCO", log.INFO, "--- Monitored arguments current state ---")
    if DISCO_MONITORED_ARGS then
        local dev0b = GetDevice(0)
        for argNum, label in pairs(DISCO_MONITORED_ARGS) do
            local v = (dev0b and type(dev0b) == "userdata")
                       and dev0b:get_argument_value(argNum) or "N/A"
            log.write("DISCO", log.INFO,
                "  " .. label .. " [" .. argNum .. "] = " .. tostring(v))
        end
    end

    log.write("DISCO", log.INFO, "=== END DISCO DEBUG DUMP ===")
end

-- =============================================================================
-- SECTION 5 — Aircraft Type Identification
-- =============================================================================

-- IMPLEMENTATION NOTE FOR CODING AGENT:
--
-- The aircraft type string ("F-4E", "F-14B", etc.) needs to come from somewhere
-- reliable. DCS provides several options:
--
-- Option A (test first): LoGetSelfData() table
--   - Run DEBUG_DUMP once with F-4E loaded.
--   - Inspect dcs.log for the SelfData.* fields.
--   - Find the field that contains the module type string.
--   - Hard-code the field access: selfData.Type or selfData.typeName etc.
--
-- Option B: Parse DCS's AircraftName from a known file
--   - DCS writes the current aircraft name to some log files.
--   - Not recommended: file I/O in Export.lua can cause performance issues.
--
-- Option C: Read from in-mission Lua variable
--   - If the mission scripting environment sets a global variable with the
--     aircraft name, Export.lua can sometimes read it, though this is
--     environment-dependent and fragile.
--
-- Option D: Use a fixed lookup based on known DCS behavior
--   - Some aircraft type strings are exposed via LoGetObjectById() using the
--     player's own ID from LoGetPlayerPlaneId().
--   - Example:
--       local playerId = LoGetPlayerPlaneId()
--       local obj = LoGetWorldObjects()  (SP only when LoIsObjectExportAllowed())
--       if obj and playerId then
--           local playerObj = obj[playerId]
--           if playerObj then acType = playerObj.Name end
--       end
--   - This works in single player when object export is enabled.
--   - In multiplayer or when disabled, fall back to an empty string.
--
-- The coding agent should implement Option A first, verify with DEBUG_DUMP,
-- then add Option D as a fallback. The aircraft type string needs to be
-- correct for the Connection tab to display the module name.

-- =============================================================================
-- END OF DiscoExport.lua
-- =============================================================================
```

---

## Section 2 — DiscoArguments.lua: Complete Specification

```lua
-- =============================================================================
-- Disco Flight Assistant — Argument Monitoring Table
-- Version: 1.0
-- Deploy to: Saved Games\DCS\Scripts\Disco\DiscoArguments.lua
--
-- This file defines which DCS cockpit argument numbers to monitor.
-- When any monitored argument's value changes by more than 0.005,
-- it is included in the next packet sent to Disco.exe under "args".
--
-- HOW TO FIND ARGUMENT NUMBERS:
-- 1. Open DCS with the target aircraft loaded.
-- 2. Open the DCS Witchcraft Lua console.
-- 3. Run: for i=0,999 do local v=GetDevice(0):get_argument_value(i) if v~=0 then print(i,v) end end
-- 4. Note the snapshot.
-- 5. Trigger the cockpit state change (press button, flip switch, etc.)
-- 6. Re-run and compare to find which argument changed.
-- 7. Update this file with the correct argument number.
--
-- After updating this file, send "ARGS_RELOAD\n" to Disco's inbound port (7780)
-- to hot-reload without restarting DCS.
--
-- ARGUMENT TABLE FORMAT:
-- DISCO_MONITORED_ARGS[argNum] = "friendly_name"
--   argNum      : integer, the DCS argument number for GetDevice(0):get_argument_value()
--   friendly_name: string label used in debug logs and the Disco event system
--
-- NOTE: All values here are for GetDevice(0). If an indicator is found on a
-- different device ID during Witchcraft discovery, a separate monitoring block
-- for that device must be implemented in DiscoExport.lua.
-- =============================================================================

DISCO_MONITORED_ARGS = {

    -- =========================================================================
    -- F-4E ALR-46 RWR INDICATOR LIGHTS
    -- =========================================================================
    -- IMPORTANT: Values of 999 are PLACEHOLDERS.
    -- These must be replaced with real argument numbers discovered via Witchcraft.
    -- Do not rely on DCS-BIOS address mappings — use Witchcraft discovery directly.
    -- See DISCO_DCS_INTERFACE_RESEARCH.md Section 10 for the complete procedure.

    [999] = "rwr_launch",       -- MISSILE LAUNCH light (PLT panel)
                                -- Test: Fly into SAM engagement range.
                                -- Expected: 0.0 → 1.0 when light illuminates.
                                -- Also check WSO panel variant if different arg number.

    [999] = "rwr_activity",     -- ACTIVITY light (SAM guidance commands received)
                                -- Test: SAM locks on without launch.
                                -- Expected: 0.0 → 1.0

    [999] = "rwr_handoff",      -- HANDOFF mode indicator light
                                -- Test: Press HANDOFF button on RWR panel.
                                -- Expected: 0.0 → 1.0 when diamond mode engaged.

    [999] = "rwr_unknown",      -- UNKNOWN emitter indicator
                                -- Test: Unknown radar emitter detected.
                                -- Expected: 0.0 → 1.0

    [999] = "rwr_power",        -- RWR System power state
                                -- Test: Toggle RWR power button.
                                -- Expected: 0.0 (off) ↔ 1.0 (on)

    [999] = "rwr_search",       -- SEARCH mode active indicator
                                -- Test: Press SEARCH button.
                                -- Expected: 0.0 → 1.0

    [999] = "rwr_priority",     -- PRIORITY mode indicator (vs OPEN mode)
                                -- Test: Press PRIORITY button.
                                -- Expected: 0.0 → 1.0 (and rwr_open → 0.0)

    [999] = "rwr_open",         -- OPEN mode indicator (default)
                                -- Should be 1.0 at startup, 0.0 in PRIORITY mode.

    [999] = "rwr_low_alt",      -- LOW ALT mode active
                                -- Test: Press LOW ALT button.

    -- =========================================================================
    -- F-4E GEAR AND FLIGHT CONTROLS (for WSO callouts)
    -- =========================================================================
    -- These have more stable argument numbers and are useful for Disco to
    -- monitor independently of DCS-BIOS.

    [999] = "gear_handle",      -- Landing gear handle position
                                -- 0.0 = UP, 1.0 = DOWN
                                -- Test: Lower and raise gear.

    [999] = "flap_handle",      -- Flap handle position
                                -- 0.0 = UP, 1.0 = FULL
                                -- Test: Extend and retract flaps.

    [999] = "speedbrake",       -- Speedbrake position
                                -- Test: Extend speedbrake.

    -- =========================================================================
    -- F-4E WEAPON SYSTEM INDICATORS
    -- =========================================================================

    [999] = "master_arm",       -- Master Arm switch state
                                -- 0.0 = SAFE, 1.0 = ARMED
                                -- Test: Toggle master arm.

    -- =========================================================================
    -- F-4E FUEL / ENGINE (supplement to Lo* function data)
    -- =========================================================================
    -- NOTE: Fuel and RPM data comes from LoGetEngineInfo() in the main packet.
    -- Only add argument monitoring here for things NOT available via Lo* functions.

    -- =========================================================================
    -- ADD FUTURE ARGUMENTS BELOW
    -- =========================================================================
    -- Follow this format:
    -- [argNum] = "descriptive_name",   -- What it is, how to test it

}

-- =========================================================================
-- DEVICE ID REFERENCE — F-4E
-- =========================================================================
-- The argument table above uses GetDevice(0) for all entries.
-- If Witchcraft discovery reveals an indicator is on a different device,
-- add the device ID here for reference and update DiscoExport.lua to
-- poll that device separately.
--
-- To discover device IDs, open:
-- [DCS Install]\Mods\aircraft\F-4E\Cockpit\Scripts\devices.lua
-- All devices and their numeric IDs are listed there.
--
-- Common F-4E devices (verify from devices.lua):
-- 0 = Main Panel (most visual indicators)
-- 1 = ?  (verify)
-- 2 = ?  (verify)
-- 3 = Armament / weapon system
-- 4 = ?  (verify)
-- 5 = ?  (verify)
-- 6 = RWR / Electronic Warfare (likely — verify)

DISCO_DEVICE_IDS = {
    MAIN_PANEL = 0,     -- Confirmed: visual argument values
    -- Add verified device IDs below after checking devices.lua
}

-- =========================================================================
-- WITCHCRAFT DISCOVERY LOG
-- =========================================================================
-- Record discoveries here so future maintainers know how each argument was found.
-- Format: [argNum] = {date, tester, method, notes}
--
-- Example (placeholder):
-- DISCO_ARG_DISCOVERY_LOG = {
--     [156] = {date="2026-03-01", tester="Disco Dev", method="Witchcraft baseline/delta",
--               notes="F-4E MISSILE LAUNCH light. Confirmed 0→1 in 3 tests with SA-6."}
-- }

DISCO_ARG_DISCOVERY_LOG = {
    -- Populate after Witchcraft sessions
}
```

---

## Section 3 — Witchcraft Discovery Session Script

The following Lua code should be run in the DCS Witchcraft console (or DCS Lua debug console) during argument discovery. Save this as a reference script.

```lua
-- ============================================================
-- DISCO Argument Discovery Script
-- Run in DCS Witchcraft Console or Lua Debug Console
-- ============================================================

-- STEP 1: Run this BEFORE triggering the cockpit state change.
-- This creates a baseline snapshot.
_DISCO_BASELINE = {}
for i = 0, 999 do
    local ok, v = pcall(function() return GetDevice(0):get_argument_value(i) end)
    if ok and v then
        _DISCO_BASELINE[i] = v
    end
end
print("DISCO: Baseline captured. " ..
    (function() local n=0 for _ in pairs(_DISCO_BASELINE) do n=n+1 end return n end)()
    .. " non-nil arguments found.")

-- ============================================================
-- PAUSE HERE: Trigger the cockpit state change.
-- (e.g., press HANDOFF button, fly into SAM range, etc.)
-- Then run STEP 2.
-- ============================================================

-- STEP 2: Run this AFTER the state change.
-- Prints only the arguments whose values changed.
_DISCO_CHANGED = {}
for i = 0, 999 do
    local ok, v = pcall(function() return GetDevice(0):get_argument_value(i) end)
    if ok and v then
        local b = _DISCO_BASELINE[i]
        if b == nil and math.abs(v) > 0.005 then
            table.insert(_DISCO_CHANGED, string.format("NEW    arg[%03d]: nil → %.4f", i, v))
        elseif b ~= nil and math.abs(v - b) > 0.005 then
            table.insert(_DISCO_CHANGED, string.format("CHANGE arg[%03d]: %.4f → %.4f", i, b, v))
        end
    end
end

if #_DISCO_CHANGED == 0 then
    print("DISCO: No argument changes detected. Was the state change triggered?")
else
    print("DISCO: " .. #_DISCO_CHANGED .. " argument(s) changed:")
    for _, s in ipairs(_DISCO_CHANGED) do print("  " .. s) end
end

-- ============================================================
-- OPTIONAL STEP 3: Check specific other device IDs if device 0 showed nothing.
-- Replace DEVICE_ID_TO_CHECK with the suspected device number.
-- ============================================================

-- DEVICE_ID_TO_CHECK = 6   -- e.g., RWR device
-- for i = 0, 999 do
--     local ok, v = pcall(function()
--         return GetDevice(DEVICE_ID_TO_CHECK):get_argument_value(i)
--     end)
--     if ok and v and math.abs(v) > 0.005 then
--         print(string.format("dev[%d] arg[%03d] = %.4f", DEVICE_ID_TO_CHECK, i, v))
--     end
-- end
```

---

## Section 4 — Transport Protocol Specification

This section is the authoritative reference for the binary/text protocols. Both the C++ receiver and the Lua sender must agree precisely on these formats.

### 4.1 Outbound Packets (DCS → Disco.exe, UDP port 7779)

Each packet is a single UTF-8 JSON object terminated by `\n`. One packet per send operation (no packet fragmentation at the application level). Maximum packet size is bounded by the argument list size; typical size is 200–600 bytes per frame.

**Full schema:**
```json
{
  "t":    1234.567,        // float: DCS model time in seconds
  "ac":   "F-4E",          // string: aircraft type identifier (may be empty if unknown)
  "ias":  92.15,           // float: indicated airspeed m/s (multiply by 1.94384 for knots)
  "tas":  105.33,          // float: true airspeed m/s
  "mach": 0.3102,          // float: Mach number
  "alt":  4572.0,          // float: barometric altitude meters MSL
  "agl":  4321.0,          // float: radar altitude meters AGL
  "vs":   -2.15,           // float: vertical speed m/s (negative = descending)
  "hdg":  1.2345,          // float: magnetic heading radians (0 = N, π/2 = E)
  "aoa":  0.0523,          // float: angle of attack radians
  "gx":   0.01,            // float: longitudinal G (positive = forward)
  "gy":   1.01,            // float: normal G (positive = up; 1.0 = level flight)
  "gz":   -0.02,           // float: lateral G (positive = right)
  "fi":   3210.5,          // float: internal fuel kg
  "fe":   0.0,             // float: external fuel kg
  "rpmL": 85.3,            // float: left engine RPM %
  "rpmR": 85.1,            // float: right engine RPM %
  "args": {                // object: ONLY present if at least one argument changed
    "156": 1.0,            // key = argument number (string), value = new float value
    "234": 0.0
  }
}
```

**Omission rules:**
- `"args"` is omitted (not `null`) when no monitored arguments changed this frame
- All float fields are always present even if the Lo* function returns nil (use 0.0)
- `"ac"` is always present but may be empty string `""` if type cannot be determined

**Packet rate:** Default 20 Hz (every 50ms). Adjustable via `DISCO_SEND_INTERVAL` in `DiscoExport.lua`. The C++ receiver must be robust to variable rates (packets may arrive faster if interval is 0, or slower if DCS pauses).

### 4.2 Inbound Commands (Disco.exe → DCS, UDP port 7780)

Each command is a single ASCII line terminated by `\n`. Commands are processed non-blocking, max 10 per frame.

**Defined commands:**

```
CLICK <deviceId> <cmdId> <value>\n
```
- `deviceId` : integer (0–99), the DCS device ID for GetDevice()
- `cmdId`    : integer, the performClickableAction command number from clickabledata.lua
- `value`    : float (e.g., 1.0, -1.0, 0.5), the value to send

```
ARGS_RELOAD\n
```
- Reloads `DiscoArguments.lua` without restarting DCS.
- Use after updating argument numbers during development.

```
DEBUG_DUMP\n
```
- Writes complete cockpit state dump to `dcs.log`.
- Writes all non-zero arguments from device 0.
- Writes all monitored argument current values.
- Writes complete `LoGetSelfData()` table.

```
PING\n
```
- Currently a no-op. Reserved for latency measurement.

---

## Section 5 — Installation and Coexistence Rules

### 5.1 Export.lua chain-loading

The snippet added to the user's `Export.lua` must be inside a `pcall()`. This ensures a crash in Disco's plugin does not kill other Export.lua functionality (SRS, Tacview, etc.):

```lua
-- DISCO FLIGHT ASSISTANT — add to Saved Games\DCS\Scripts\Export.lua
local _discoOk, _discoErr = pcall(function()
    local _lfs = require("lfs")
    dofile(_lfs.writedir() .. "Scripts\\Disco\\DiscoExport.lua")
end)
if not _discoOk then
    log.write("DISCO", log.ERROR, "DiscoExport.lua load failed: " .. tostring(_discoErr))
end
-- END DISCO
```

All Disco Lua globals use the `DISCO_` prefix to avoid collisions with other Export.lua plugins.

### 5.2 DCS-BIOS coexistence (if user needs it for other tools)

If the user has DCS-BIOS installed for use with other tools (Helios, StreamDeck, etc.), the two can coexist. The user's Export.lua would have both chain-load snippets. Disco uses port 7779; DCS-BIOS uses port 7778. There is no conflict.

Disco does not need to interact with DCS-BIOS in any way. Disco reads directly from `GetDevice(0)` and Lo* functions, not from DCS-BIOS's UDP stream.

### 5.3 DCS update resilience

When DCS or the F-4E module updates:
1. Argument numbers in `DiscoArguments.lua` should be re-verified using the Witchcraft discovery process.
2. Lo* function availability rarely changes (these are part of DCS's stable export API).
3. The JSON schema Disco.exe parses is fixed; new fields can be added without breaking the parser (nlohmann/json `value()` calls return defaults for missing fields).

---

## Section 6 — Testing Checklist for the Lua Plugin

Run these tests before declaring Phase 2 complete (before any C++ work begins).

### 6.1 Basic connectivity test

```python
# Simple Python UDP listener — run before launching DCS
import socket
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.bind(("127.0.0.1", 7779))
s.settimeout(5)
count = 0
while count < 20:
    try:
        data, addr = s.recvfrom(8192)
        print(data.decode('utf-8').strip())
        count += 1
    except socket.timeout:
        print("Timeout — is DCS running with Export.lua configured?")
        break
s.close()
```

**Expected:** 20 JSON packets at ~20 Hz. IAS, altitude, heading, mach values are non-zero and reasonable for the current flight state.

### 6.2 Aircraft type field test

1. Start DCS with F-4E.
2. Capture first 5 packets.
3. Verify `"ac"` field is not empty.
4. If empty: send `DEBUG_DUMP\n` via UDP to port 7780 and inspect `dcs.log` for the SelfData fields.

### 6.3 Argument delta test

1. Start DCS with F-4E on ground, RWR powered off.
2. Capture 10 packets — verify no `"args"` key is present (nothing changing).
3. Toggle a known-good switch (e.g., gear handle).
4. Verify next packet contains `"args"` with the gear argument number and new value.
5. Switch back — verify subsequent packet shows return to original value.
6. After that, verify `"args"` disappears again (no unnecessary noise).

### 6.4 Click command test

1. Send via Python:
   ```python
   import socket
   s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
   # Replace 6 and 3147 with the real RWR HANDOFF device/command IDs
   s.sendto(b"CLICK 6 3147 1.0\n", ("127.0.0.1", 7780))
   s.close()
   ```
2. Verify the HANDOFF button illuminates in the F-4E 3D cockpit.

### 6.5 Error recovery test

1. Close DCS mid-mission.
2. Restart DCS.
3. Verify Disco.exe detects disconnect (via heartbeat timeout) and reconnects automatically when DCS restarts.
4. Verify no Lua errors in `dcs.log` after reconnect.

### 6.6 ARGS_RELOAD test

1. Add a dummy argument `[0] = "test_zero"` to `DiscoArguments.lua`.
2. Send `ARGS_RELOAD\n` to port 7780.
3. Verify `dcs.log` shows "DiscoArguments.lua reloaded successfully."
4. Remove the dummy argument, reload again.
5. Verify it's gone from subsequent packets.

---

*End of Disco Export.lua Plugin Implementation Reference (Part 2 of 2)*
