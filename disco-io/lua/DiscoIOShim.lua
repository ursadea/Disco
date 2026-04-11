-- =============================================================================
-- DiscoIOShim.lua
-- Minimal DCS World export hook shim for Disco-IO.
-- Deployed to: Saved Games\DCS\Scripts\DiscoIO\DiscoIOShim.lua
-- Loaded by Export.lua chain (add to Saved Games\DCS\Scripts\Export.lua):
--   pcall(dofile, lfs.writedir() .. [[Scripts\DiscoIO\DiscoIOShim.lua]])
--
-- Lua 5.1 only (DCS World interpreter).
-- No Lua 5.4 syntax (no <const>, no <close>, no integer division //).
-- =============================================================================

-- =============================================================================
-- SECTION 0 — Chaining: capture previous export hooks before replacing them
-- Follows the same pattern as DiscoExport.lua so both scripts coexist safely.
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

local DISCO_IO_HOST  = "239.255.50.10"  -- multicast group (C++ joins this group on port 5010)
local EXPORT_PORT    = 5010   -- C++ library listens on this multicast port
local IMPORT_PORT    = 7778   -- C++ library sends commands here; DCS listens here

-- DCS aircraft name string (must match LoGetSelfData().Name)
local AIRCRAFT_NAME  = "F-4E"

-- ---------------------------------------------------------------------------
-- Section 3 — Address Map
-- Maps monitored cockpit arguments to their DCS-BIOS address/mask/shift.
-- Derived from disco-io/data/F-4E.json — same data, Lua format.
-- Integer encoding: (raw_arg_value / lim_max) * max_value → integer
-- ---------------------------------------------------------------------------

-- arg → { device_id, address, mask, shift_by, max_value, lim_max }
local ARG_MAP = {
    -- MASTER_ARM_SW: device 27, cmd 3003, arg 247
    -- value range: 0.0 (SAFE) to 1.0 (ARM) → 1-bit integer at 0x1000 mask 0x8000
    [247] = { device_id = 27, address = 0x1000, mask = 0x8000, shift_by = 15,
              max_value = 1, lim_max = 1.0 },

    -- HUD_MODE: device 31, cmd 3001, arg 271
    -- value range: 0.0 – 0.9996 in 0.1666 steps (6 positions) → 0x1002 mask 0x000F
    [271] = { device_id = 31, address = 0x1002, mask = 0x000F, shift_by = 0,
              max_value = 5, lim_max = 0.9996 },
}

-- CommonData addresses (read from LoGetSelfData, not from GetDevice args)
local ADDR_UPDATE_COUNTER = 0x0000   -- byte 0 of word at 0x0000
local ADDR_ACFT_NAME      = 0x0002   -- 24-byte string
local ADDR_ALT_MSL_FT     = 0x0440   -- uint16 feet
local ADDR_IAS_KTS        = 0x044A   -- uint16 knots

-- ---------------------------------------------------------------------------
-- Section 4 — Binary Packet Builder
-- Spec §4.4 / §4.5: little-endian uint16 address + length + data bytes.
-- The sync sentinel 0x55 0x55 0x55 0x55 must never appear in data.
-- ---------------------------------------------------------------------------

-- Pack a 16-bit value as two little-endian bytes
local function packU16LE(val)
    val = val % 65536  -- ensure 16-bit range
    return string.char(val % 256, math.floor(val / 256) % 256)
end

-- Build a single write record: address (2) + length (2) + data (2)
-- For a single 16-bit integer word the data is always 2 bytes.
local function makeRecord(addr, word)
    local data = packU16LE(word)
    -- Split if the data bytes would form the sync sentinel when prefixed by addr+len
    -- The guard below prevents 0x55 0x55 0x55 0x55 inside the packet.
    -- Full address+len+data sequence that would be 55 55 55 55:
    --   addr=0x5555, len=0x5555 is treated as sync by the parser — split it.
    if addr == 0x5555 then
        -- Force a split by emitting a zero-length placeholder then the real record
        return packU16LE(0x5554) .. packU16LE(0) .. packU16LE(addr) .. packU16LE(2) .. data
    end
    return packU16LE(addr) .. packU16LE(2) .. data
end

-- Build a string write record (variable length, always even)
local function makeStringRecord(addr, str, max_length)
    -- Pad or truncate to exactly max_length bytes
    local padded = str .. string.rep("\0", max_length)
    padded = string.sub(padded, 1, max_length)
    -- Ensure even length
    if #padded % 2 ~= 0 then padded = padded .. "\0" end
    return packU16LE(addr) .. packU16LE(#padded) .. padded
end

-- Assemble a complete frame with sync sentinel prepended
local function buildFrame(records)
    local frame = "\x55\x55\x55\x55"
    for i = 1, #records do
        frame = frame .. records[i]
    end
    return frame
end

-- ---------------------------------------------------------------------------
-- Section 5 — Delta Tracker
-- prev_state[address] = last uint16 value sent; avoids redundant writes.
-- ---------------------------------------------------------------------------

local prev_state    = {}  -- [address] = last uint16 word value
local update_counter = 0  -- wraps at 256

-- Encode a cockpit argument value to a DCS-BIOS integer
-- raw: float from get_argument_value()
-- map_entry: entry from ARG_MAP
local function encodeArgToWord(raw, map_entry)
    if map_entry.lim_max == 0 then return 0 end
    local normalised = raw / map_entry.lim_max
    if normalised < 0 then normalised = 0 end
    if normalised > 1 then normalised = 1 end
    local int_val = math.floor(normalised * map_entry.max_value + 0.5)
    -- Pack into the word using mask/shift
    -- Read current word (may have other bits from other controls at same address)
    local current = prev_state[map_entry.address] or 0
    -- A proper pack: clear masked bits then set new value
    local cleared = bit.band(current, bit.bnot(map_entry.mask))
    local packed  = bit.bor(cleared, bit.lshift(int_val, map_entry.shift_by))
    return packed
end

-- ---------------------------------------------------------------------------
-- Section 6 — Command Dispatch Table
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
    --
    -- Root cause of "same direction twice fails": performClickableAction is
    -- deduplicated by DCS — if the value sent equals the last value DCS
    -- received for that cmd_id the call is silently ignored.  Sending a fixed
    -- delta of ±0.1666 means the second consecutive INC sends the SAME float
    -- value as the first, so DCS ignores it.
    --
    -- Fix: read the current physical knob position from arg 271, compute the
    -- ABSOLUTE next position, and send that.  Because the knob has physically
    -- moved since the last command, the new absolute value always differs →
    -- DCS never deduplicates it.
    HUD_MODE = {
        device_id = 31,
        cmd_id    = 3001,
        fixed_step = function(arg_str)
            local dev0  = GetDevice(0)
            local dev31 = GetDevice(31)
            if not dev31 then return end
            -- Read current physical position (arg 271, range 0.0–0.9996)
            local current = 0.0
            if dev0 then
                current = dev0:get_argument_value(271) or 0.0
            end
            -- Compute absolute next position; clamp to valid range [0, 5/6]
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
-- Sockets (module-level, managed in Start/Stop hooks)
-- ---------------------------------------------------------------------------

local udp_out = nil   -- send export data to C++ library
local udp_in  = nil   -- receive commands from C++ library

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

    -- Export socket: send binary frames to DISCO_IO_HOST:EXPORT_PORT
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

    -- Reset delta state
    prev_state    = {}
    update_counter = 0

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
    prev_state = {}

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
-- Sample cockpit state, build binary delta packet, send to C++ library.
-- ---------------------------------------------------------------------------

function LuaExportAfterNextFrame()
    if udp_out then
        local records = {}

        -- 1. MetadataStart: _UPDATE_COUNTER (low byte of word at 0x0000)
        update_counter = (update_counter + 1) % 256
        local meta_word = update_counter  -- mask 0x00FF, shift 0
        if prev_state[ADDR_UPDATE_COUNTER] ~= meta_word then
            prev_state[ADDR_UPDATE_COUNTER] = meta_word
            table.insert(records, makeRecord(ADDR_UPDATE_COUNTER, meta_word))
        end

        -- 2. MetadataStart: _ACFT_NAME (string at 0x0002, 24 bytes)
        local self_data = LoGetSelfData()
        local acft_name = ""
        if self_data and self_data.Name then
            acft_name = self_data.Name
        end
        -- Always send on first frame (prev_state won't have the string key)
        if prev_state["_ACFT_NAME"] ~= acft_name then
            prev_state["_ACFT_NAME"] = acft_name
            table.insert(records, makeStringRecord(ADDR_ACFT_NAME, acft_name, 24))
        end

        -- 3. CommonData: ALT_MSL_FT and IAS_KTS
        -- Use dedicated export APIs — more reliable than LoGetSelfData fields.
        -- LoGetAltitudeAboveSeaLevel() → metres MSL (number or nil)
        -- LoGetIndicatedAirSpeed()     → m/s IAS    (number or nil)
        do
            local raw_alt  = LoGetAltitudeAboveSeaLevel and LoGetAltitudeAboveSeaLevel()
            local alt_m    = (type(raw_alt) == "number") and raw_alt or 0
            local alt_ft   = math.floor(alt_m * 3.28084 + 0.5)
            local alt_word = math.min(65535, math.max(0, alt_ft))
            if prev_state[ADDR_ALT_MSL_FT] ~= alt_word then
                prev_state[ADDR_ALT_MSL_FT] = alt_word
                table.insert(records, makeRecord(ADDR_ALT_MSL_FT, alt_word))
            end

            local raw_ias  = LoGetIndicatedAirSpeed and LoGetIndicatedAirSpeed()
            local ias_ms   = (type(raw_ias) == "number") and raw_ias or 0
            local ias_kts  = math.floor(ias_ms * 1.94384 + 0.5)
            local ias_word = math.min(65535, math.max(0, ias_kts))
            if prev_state[ADDR_IAS_KTS] ~= ias_word then
                prev_state[ADDR_IAS_KTS] = ias_word
                table.insert(records, makeRecord(ADDR_IAS_KTS, ias_word))
            end
        end

        -- 4. Aircraft-specific args
        local dev0 = GetDevice(0)
        for arg_num, map_entry in pairs(ARG_MAP) do
            local raw = 0
            if dev0 then
                raw = dev0:get_argument_value(arg_num) or 0
            end
            local word = encodeArgToWord(raw, map_entry)
            -- Only emit if address word changed
            if prev_state[map_entry.address] ~= word then
                prev_state[map_entry.address] = word
                table.insert(records, makeRecord(map_entry.address, word))
            end
        end

        -- 5. Send frame (even if no records, sync sentinel is still useful)
        local frame = buildFrame(records)
        pcall(function() udp_out:send(frame) end)
    end

    -- Chain
    if PrevShim.LuaExportAfterNextFrame then
        pcall(PrevShim.LuaExportAfterNextFrame)
    end
end
