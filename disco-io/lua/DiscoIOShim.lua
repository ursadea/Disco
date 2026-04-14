-- =============================================================================
-- DiscoIOShim.lua
-- Minimal DCS World export hook shim for Disco-IO.
-- Deployed to: Saved Games\DCS\Scripts\DiscoIO\DiscoIOShim.lua
-- Loaded by Export.lua chain (add to Saved Games\DCS\Scripts\Export.lua):
--   pcall(dofile, lfs.writedir() .. [[Scripts\DiscoIO\DiscoIOShim.lua]])
--
-- Lua 5.1 only (DCS World interpreter).
-- No Lua 5.4 syntax (no <const>, no <close>, no integer division //).
--
-- Export format: plain-text UDP datagram, TAB-delimited KEY:VALUE tokens.
--   _UPDATE_COUNTER:N\tALT_MSL_FT:N\tIAS_KTS:N\tMASTER_ARM_SW:N\tHUD_MODE:N\t_ACFT_NAME:S\n
-- Keys match control identifiers in disco-io/data/F-4E.json.
-- =============================================================================

-- =============================================================================
-- SECTION 0 — Chaining: capture previous export hooks before replacing them
-- =============================================================================

local PrevShim = {}
PrevShim.LuaExportStart           = LuaExportStart
PrevShim.LuaExportStop            = LuaExportStop
PrevShim.LuaExportBeforeNextFrame = LuaExportBeforeNextFrame
PrevShim.LuaExportAfterNextFrame  = LuaExportAfterNextFrame

-- ---------------------------------------------------------------------------
-- Section 1 — LuaSocket loading (robust, same approach as DiscoExport.lua)
-- DCS's export VM cannot load lua-socket.dll via require("socket") because
-- package.cpath doesn't include bin-mt/.  Load by absolute path instead.
-- ---------------------------------------------------------------------------

local socket
do
    local lfs = require("lfs")
    local dcsRoot = lfs.currentdir():gsub("/", "\\")
    local socketDllPath = dcsRoot .. "\\bin-mt\\lua-socket.dll"

    local loader, loadErr = package.loadlib(socketDllPath, "luaopen_socket_core")
    if loader then
        local core = loader()
        package.loaded["socket.core"] = core
        local socketLuaPath = dcsRoot .. "\\Scripts\\socket.lua"
        local ok, result = pcall(dofile, socketLuaPath)
        if ok then
            socket = result or _G.socket
            if socket then
                package.loaded["socket"] = socket
                log.write("DISCO-IO", log.INFO,
                    "DiscoIOShim: LuaSocket loaded from DCS bin-mt")
            else
                log.write("DISCO-IO", log.WARNING,
                    "DiscoIOShim: socket.lua loaded but socket table is nil -- using core directly")
                socket = core
                package.loaded["socket"] = socket
            end
        else
            log.write("DISCO-IO", log.WARNING,
                "DiscoIOShim: socket.lua load failed: " .. tostring(result) ..
                " -- using socket.core directly")
            socket = core
            package.loaded["socket"] = socket
        end
    else
        log.write("DISCO-IO", log.WARNING,
            "DiscoIOShim: package.loadlib failed for " .. socketDllPath .. ": " ..
            tostring(loadErr) .. " -- falling back to require(\"socket\")")
        local ok2, result2 = pcall(require, "socket")
        if ok2 then
            socket = result2
        else
            log.write("DISCO-IO", log.ERROR,
                "DiscoIOShim: socket unavailable -- UDP transport disabled. " ..
                tostring(result2))
        end
    end
end

-- ---------------------------------------------------------------------------
-- Section 2 — Configuration
-- ---------------------------------------------------------------------------

local DISCO_IO_HOST  = "239.255.50.10"  -- multicast group
local EXPORT_PORT    = 42674  -- Disco-IO export port
local IMPORT_PORT    = 7778   -- C++ library sends commands here; DCS listens here

-- ---------------------------------------------------------------------------
-- Section 3 — Command Dispatch Table
-- Used in LuaExportBeforeNextFrame to route incoming commands to cockpit devices.
-- ---------------------------------------------------------------------------

local COMMANDS = {
    -- MASTER_ARM_SW: set_state interface
    MASTER_ARM_SW = {
        device_id = 27,
        cmd_id    = 3003,
        set_state = function(arg_str)
            local v = tonumber(arg_str)
            if v == nil then return end
            -- Map 0→-1 (SAFE), 1→1 (ARM) per clickabledata convention
            local dcs_val = (v == 1) and 1 or -1
            local dev = GetDevice(27)
            if dev then dev:performClickableAction(3003, dcs_val) end
        end
    },

    -- HUD_MODE: fixed_step interface
    -- 6-position knob, lim 0.0–0.9996, step = 1/6 ≈ 0.1666
    -- Uses absolute position to avoid DCS deduplication of repeated same-direction steps.
    HUD_MODE = {
        device_id = 31,
        cmd_id    = 3001,
        fixed_step = function(arg_str)
            local dev0  = GetDevice(0)
            local dev31 = GetDevice(31)
            if not dev31 then return end
            local current = 0.0
            if dev0 then
                current = dev0:get_argument_value(271) or 0.0
            end
            local step = 1.0 / 6.0
            local next_val
            if arg_str == "INC" then
                next_val = math.min(5.0 / 6.0, current + step)
            else
                next_val = math.max(0.0, current - step)
            end
            dev31:performClickableAction(3001, next_val)
        end
    },
}

-- ---------------------------------------------------------------------------
-- Module-level state
-- ---------------------------------------------------------------------------

local udp_out        = nil   -- send export data to C++ library
local udp_in         = nil   -- receive commands from C++ library
local update_counter = 0     -- wraps at 256
local frame_count    = 0     -- used for periodic diagnostic logging

-- ---------------------------------------------------------------------------
-- LuaExportStart — called once before mission starts
-- ---------------------------------------------------------------------------

function LuaExportStart()
    if not socket then
        log.write("DISCO-IO", log.ERROR,
            "DiscoIOShim: socket unavailable, cannot open UDP sockets")
        if PrevShim.LuaExportStart then pcall(PrevShim.LuaExportStart) end
        return
    end

    -- Export socket: send text datagrams to DISCO_IO_HOST:EXPORT_PORT
    local outOk, outErr = pcall(function()
        udp_out = socket.udp()
        udp_out:setpeername(DISCO_IO_HOST, EXPORT_PORT)
    end)
    if not outOk then
        log.write("DISCO-IO", log.ERROR,
            "DiscoIOShim: failed to open export socket: " .. tostring(outErr))
    end

    -- Import socket: receive plain-text commands from C++ library
    local inOk, inErr = pcall(function()
        udp_in = socket.udp()
        udp_in:setsockname("*", IMPORT_PORT)
        udp_in:settimeout(0)  -- non-blocking
    end)
    if not inOk then
        log.write("DISCO-IO", log.ERROR,
            "DiscoIOShim: failed to open import socket: " .. tostring(inErr))
    end

    update_counter = 0
    frame_count    = 0

    log.write("DISCO-IO", log.INFO,
        "DiscoIOShim started: OUT=" .. DISCO_IO_HOST .. ":" .. EXPORT_PORT ..
        "  IN=*:" .. IMPORT_PORT)

    -- Chain
    if PrevShim.LuaExportStart then pcall(PrevShim.LuaExportStart) end
end

-- ---------------------------------------------------------------------------
-- LuaExportStop — called once after mission ends
-- ---------------------------------------------------------------------------

function LuaExportStop()
    if udp_out then udp_out:close(); udp_out = nil end
    if udp_in  then udp_in:close();  udp_in  = nil end

    -- Chain
    if PrevShim.LuaExportStop then pcall(PrevShim.LuaExportStop) end
end

-- ---------------------------------------------------------------------------
-- LuaExportBeforeNextFrame — called before each simulation frame
-- Read pending commands and dispatch them to cockpit devices.
-- ---------------------------------------------------------------------------

function LuaExportBeforeNextFrame()
    if udp_in then
        local cmd = udp_in:receive()
        while cmd do
            -- Parse "IDENTIFIER ARGUMENT\n"
            local id, arg = string.match(cmd, "^(%S+)%s+(.-)%s*$")
            if id and COMMANDS[id] then
                local entry = COMMANDS[id]
                if arg == "INC" or arg == "DEC" then
                    if entry.fixed_step then entry.fixed_step(arg) end
                elseif tonumber(arg) then
                    if entry.set_state then entry.set_state(arg) end
                else
                    if entry.action then entry.action(arg) end
                end
            end
            cmd = udp_in:receive()
        end
    end

    -- Chain
    if PrevShim.LuaExportBeforeNextFrame then
        pcall(PrevShim.LuaExportBeforeNextFrame)
    end
end

-- ---------------------------------------------------------------------------
-- LuaExportAfterNextFrame — called after each simulation frame
-- Sample cockpit state, build plain-text datagram, send to C++ library.
--
-- Datagram format (TAB-separated KEY:VALUE tokens, newline-terminated):
--   _UPDATE_COUNTER:N\tALT_MSL_FT:N\tIAS_KTS:N\tMASTER_ARM_SW:N\tHUD_MODE:N\t_ACFT_NAME:S\n
--
-- Each UDP datagram is one complete frame — no sync sentinel needed.
-- Keys match F-4E.json control identifiers so C++ can look them up directly.
-- ---------------------------------------------------------------------------

function LuaExportAfterNextFrame()
    if udp_out then
        frame_count    = frame_count + 1
        update_counter = (update_counter + 1) % 256

        -- Aircraft name
        local self_data = LoGetSelfData()
        local acft_name = (self_data and self_data.Name) and self_data.Name or ""

        -- ALT: primary = LoGetAltitudeAboveSeaLevel(); fallback = LoGetSelfData().LatLongAlt.Alt
        local raw_alt = LoGetAltitudeAboveSeaLevel and LoGetAltitudeAboveSeaLevel()
        if type(raw_alt) ~= "number" then
            if self_data and self_data.LatLongAlt and type(self_data.LatLongAlt.Alt) == "number" then
                raw_alt = self_data.LatLongAlt.Alt
            else
                raw_alt = 0
            end
        end
        local alt_ft = math.max(0, math.min(65535, math.floor(raw_alt * 3.28084 + 0.5)))

        -- IAS: primary = LoGetIndicatedAirSpeed(); fallback = LoGetTrueAirSpeed()
        local raw_ias = LoGetIndicatedAirSpeed and LoGetIndicatedAirSpeed()
        if type(raw_ias) ~= "number" then
            raw_ias = (LoGetTrueAirSpeed and LoGetTrueAirSpeed()) or 0
        end
        local ias_kts = math.max(0, math.min(65535,
            math.floor(((type(raw_ias) == "number") and raw_ias or 0) * 1.94384 + 0.5)))

        -- Cockpit args (device 0 is the virtual cockpit aggregate device)
        local dev0     = GetDevice(0)
        local marm_val = 0
        local hud_val  = 0
        if dev0 then
            -- MASTER_ARM_SW: arg 247, range 0.0 (SAFE) to 1.0 (ARM)
            local marm_raw = dev0:get_argument_value(247) or 0
            marm_val = (marm_raw > 0.5) and 1 or 0

            -- HUD_MODE: arg 271, range 0.0 – 0.9996 in 6 equal steps
            local hud_raw = dev0:get_argument_value(271) or 0
            hud_val = math.min(5, math.max(0, math.floor(hud_raw / (1.0 / 6.0) + 0.5)))
        end

        -- Diagnostic: log every 4 frames (~28 ms at 140 Hz) so raw values are visible in DCS log
        if frame_count % 4 == 0 then
            log.write("DISCO-IO", log.INFO, string.format(
                "DBG alt=%sm(%dft) ias=%sm/s(%dkts) acft=%s",
                tostring(raw_alt), alt_ft,
                tostring(raw_ias), ias_kts,
                acft_name))
        end

        -- Build and send the text datagram
        local line = string.format(
            "_UPDATE_COUNTER:%d\tALT_MSL_FT:%d\tIAS_KTS:%d\tMASTER_ARM_SW:%d\tHUD_MODE:%d\t_ACFT_NAME:%s\n",
            update_counter, alt_ft, ias_kts, marm_val, hud_val, acft_name)
        pcall(function() udp_out:send(line) end)
    end

    -- Chain
    if PrevShim.LuaExportAfterNextFrame then
        pcall(PrevShim.LuaExportAfterNextFrame)
    end
end
