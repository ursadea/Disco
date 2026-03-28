-- =============================================================================
-- Disco Flight Assistant -- DCS Export Plugin
-- Version: 1.0
-- Deploy to: Saved Games\DCS\Scripts\Disco\DiscoExport.lua
-- DO NOT EDIT argument numbers here -- edit DiscoArguments.lua instead.
--
-- PORT CONFIGURATION:
--   These ports MUST match Disco.exe's configuration in data/config/config.json
--   under the "dcs" section: "export_port" and "command_port"
--   Default ports: 7779 (export), 7780 (command)
--   If you change these ports, update BOTH this file AND config.json
--
-- Transport:
--   OUT (DCS -> Disco.exe): UDP 127.0.0.1:7779 -- JSON per frame
--   IN  (Disco.exe -> DCS): UDP 0.0.0.0:7780  -- text commands
--
-- Supported inbound commands:
--   CLICK <deviceId> <cmdId> <value>   -- performClickableAction
--   ARGS_RELOAD                        -- hot-reload DiscoArguments.lua
--   DEBUG_DUMP                         -- dump state to dcs.log
--   PING                               -- no-op (future latency probe)
--
-- TROUBLESHOOTING:
--   If Disco shows "No connection to DCS":
--   1. Verify DCS is running with this script loaded
--   2. Check firewall isn't blocking ports 7779/7780
--   3. Ensure no other tools are using these ports (e.g., DCS-BIOS uses 7778/5010)
--   4. Send DEBUG_DUMP to port 7780 to test connectivity
-- =============================================================================

local DISCO_VERSION       = "1.0"
local DISCO_OUT_HOST      = "127.0.0.1"
local DISCO_OUT_PORT      = 7779
local DISCO_IN_PORT       = 7780
local DISCO_SEND_INTERVAL = 0.05   -- seconds between packets (20 Hz cap)
                                   -- set to 0 to send every frame

-- Runtime state
local outSocket     = nil
local inSocket      = nil
local lastSendTime  = 0
local lastArgValues = {}   -- [argNum] = float, last exported value
local frameCount    = 0

-- =============================================================================
-- SECTION 1 -- Lifecycle callbacks (called by DCS)
-- =============================================================================

function LuaExportStart()
    local lfs    = require("lfs")
    local socket = require("socket")

    -- Outbound UDP socket (DCS -> Disco.exe)
    outSocket = socket.udp()
    outSocket:settimeout(0)
    local ok, err = outSocket:setpeername(DISCO_OUT_HOST, DISCO_OUT_PORT)
    if not ok then
        log.write("DISCO", log.ERROR,
            "Failed to connect outbound socket: " .. tostring(err))
        outSocket = nil
    end

    -- Inbound UDP socket (Disco.exe -> DCS, for click commands)
    inSocket = socket.udp()
    inSocket:settimeout(0)
    local ok2, err2 = inSocket:setsockname("127.0.0.1", DISCO_IN_PORT)
    if not ok2 then
        log.write("DISCO", log.WARNING,
            "Failed to bind inbound port " .. DISCO_IN_PORT ..
            ": " .. tostring(err2) ..
            " (command reception unavailable)")
        inSocket = nil
    end

    -- Log port configuration for diagnostics
    log.write("DISCO", log.INFO,
        "Port configuration: OUT=" .. DISCO_OUT_PORT .. ", IN=" .. DISCO_IN_PORT)
    log.write("DISCO", log.INFO,
        "Ensure these match config.json: dcs.export_port and dcs.command_port")
    
    -- Check for potential port conflicts with DCS-BIOS
    if DISCO_OUT_PORT == 5010 or DISCO_OUT_PORT == 7778 then
        log.write("DISCO", log.WARNING,
            "Export port " .. DISCO_OUT_PORT .. " may conflict with DCS-BIOS (ports 5010/7778)")
    end
    if DISCO_IN_PORT == 5010 or DISCO_IN_PORT == 7778 then
        log.write("DISCO", log.WARNING,
            "Command port " .. DISCO_IN_PORT .. " may conflict with DCS-BIOS (ports 5010/7778)")
    end
    
    -- Load argument monitoring table
    local argPath = lfs.writedir() .. "Scripts\\Disco\\DiscoArguments.lua"
    local argOk, argErr = pcall(dofile, argPath)
    if not argOk then
        log.write("DISCO", log.WARNING,
            "DiscoArguments.lua not found or error: " .. tostring(argErr) ..
            " (argument monitoring disabled)")
        if DISCO_MONITORED_ARGS == nil then
            DISCO_MONITORED_ARGS = {}
        end
    end

    -- Pre-populate lastArgValues so we do not send a flood on the first frame
    local initOk, initErr = pcall(function()
        local dev0 = GetDevice(0)
        if dev0 and type(dev0) == "userdata" then
            for argNum, _ in pairs(DISCO_MONITORED_ARGS) do
                lastArgValues[argNum] = dev0:get_argument_value(argNum) or 0.0
            end
        end
    end)
    if not initOk then
        log.write("DISCO", log.WARNING,
            "Argument pre-population failed: " .. tostring(initErr))
    end

    log.write("DISCO", log.INFO,
        "Disco Export Plugin v" .. DISCO_VERSION .. " started.")
    log.write("DISCO", log.INFO,
        "OUT -> " .. DISCO_OUT_HOST .. ":" .. DISCO_OUT_PORT ..
        "  IN <- port " .. DISCO_IN_PORT)
end

-- Called after every simulation frame -- builds and sends the JSON packet
function LuaExportAfterNextFrame()
    if outSocket == nil then return end

    frameCount = frameCount + 1

    -- Rate limiting
    local now = LoGetModelTime() or 0
    if DISCO_SEND_INTERVAL > 0 and (now - lastSendTime) < DISCO_SEND_INTERVAL then
        return
    end
    lastSendTime = now

    local packet = buildPacket(now)
    if packet then
        local ok, err = outSocket:send(packet)
        if not ok and err ~= "timeout" then
            log.write("DISCO", log.WARNING, "Send error: " .. tostring(err))
        end
    end
end

-- Called before every simulation frame -- drains the inbound command queue
function LuaExportBeforeNextFrame()
    if inSocket == nil then return end

    -- Non-blocking drain -- process at most 10 commands per frame
    local iterations = 0
    repeat
        local data, _ = inSocket:receive()
        if data then
            processCommand(data)
        end
        iterations = iterations + 1
    until data == nil or iterations > 10
end

function LuaExportStop()
    if outSocket then outSocket:close(); outSocket = nil end
    if inSocket  then inSocket:close();  inSocket  = nil end
    log.write("DISCO", log.INFO, "Disco Export Plugin stopped.")
end

-- =============================================================================
-- SECTION 2 -- Packet builder
-- =============================================================================

-- Returns a compact JSON string for the current frame, or nil on error.
function buildPacket(modelTime)
    local ok, result = pcall(function()

        -- 2.1 Flight data via Lo* functions (work for all HF modules)
        local ias   = LoGetIndicatedAirSpeed()
        local tas   = LoGetTrueAirSpeed()
        local mach  = LoGetMachNumber()
        local alt   = LoGetAltitudeAboveSeaLevel()
        local agl   = LoGetAltitudeAboveGroundLevel()
        local vs    = LoGetVerticalVelocity()
        local hdg   = LoGetMagneticYaw()
        local aoa   = LoGetAngleOfAttack()
        local accel = LoGetAccelerationUnits()

        local eng = LoGetEngineInfo()
        local fuelInt, fuelExt, rpmL, rpmR = 0, 0, 0, 0
        if eng then
            fuelInt = eng.fuel_internal or 0
            fuelExt = eng.fuel_external or 0
            rpmL    = (eng.RPM and eng.RPM.left)  or 0
            rpmR    = (eng.RPM and eng.RPM.right) or 0
        end

        -- 2.2 Aircraft type identification
        -- Option A: LoGetSelfData() -- field name varies by DCS version.
        -- Send DEBUG_DUMP once to find the correct field name for the F-4E.
        -- Option D: LoGetWorldObjects() player entry (SP only).
        -- Both options tried below; first non-empty string wins.
        local acType = ""

        -- Option A
        local sdOk, sd = pcall(LoGetSelfData)
        if sdOk and sd then
            -- Try common field names in order of likelihood
            acType = sd.Type or sd.typeName or sd.UnitType or sd.Name or ""
        end

        -- Option D (SP fallback when object export is allowed)
        if acType == "" and LoIsObjectExportAllowed and LoIsObjectExportAllowed() then
            local pidOk, pid = pcall(LoGetPlayerPlaneId)
            if pidOk and pid then
                local woOk, wo = pcall(LoGetWorldObjects)
                if woOk and wo and wo[pid] then
                    acType = wo[pid].Name or wo[pid].Type or ""
                end
            end
        end

        -- 2.3 Argument delta collection
        local changedArgs = {}
        local dev0 = GetDevice(0)
        if dev0 and type(dev0) == "userdata" then
            for argNum, _ in pairs(DISCO_MONITORED_ARGS) do
                local cur  = dev0:get_argument_value(argNum) or 0.0
                local last = lastArgValues[argNum] or 0.0
                if math.abs(cur - last) > 0.005 then
                    changedArgs[tostring(argNum)] = cur
                    lastArgValues[argNum] = cur
                end
            end
        end

        -- 2.4 Assemble JSON (no library available in DCS Lua)
        local argsJSON = buildArgsJSON(changedArgs)

        local gx = (accel and accel.x) or 0
        local gy = (accel and accel.y) or 0
        local gz = (accel and accel.z) or 0

        return string.format(
            '{"t":%.3f,"ac":"%s","ias":%.2f,"tas":%.2f,"mach":%.4f,' ..
            '"alt":%.1f,"agl":%.1f,"vs":%.2f,"hdg":%.5f,"aoa":%.4f,' ..
            '"gx":%.3f,"gy":%.3f,"gz":%.3f,' ..
            '"fi":%.1f,"fe":%.1f,"rpmL":%.2f,"rpmR":%.2f%s}',
            modelTime,
            escapeJSON(acType),
            ias  or 0, tas  or 0, mach or 0,
            alt  or 0, agl  or 0, vs   or 0,
            hdg  or 0, aoa  or 0,
            gx, gy, gz,
            fuelInt, fuelExt, rpmL, rpmR,
            argsJSON
        )
    end)

    if ok then
        return result
    else
        log.write("DISCO", log.WARNING, "buildPacket error: " .. tostring(result))
        return nil
    end
end

-- Builds the "args" JSON fragment for changed arguments.
-- Returns empty string when nothing changed.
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

-- Minimal JSON string escaping for DCS unit/aircraft name strings
function escapeJSON(str)
    if str == nil then return "" end
    str = tostring(str)
    str = str:gsub('\\', '\\\\')
    str = str:gsub('"',  '\\"')
    str = str:gsub('\n', '\\n')
    str = str:gsub('\r', '\\r')
    str = str:gsub('\t', '\\t')
    return str
end

-- =============================================================================
-- SECTION 3 -- Inbound command processing
-- =============================================================================

-- Command wire format from Disco.exe:
--   "CLICK <deviceId> <cmdId> <value>\n"   -> performClickableAction
--   "ARGS_RELOAD\n"                         -> hot-reload DiscoArguments.lua
--   "DEBUG_DUMP\n"                          -> write state to dcs.log
--   "PING\n"                               -> no-op

function processCommand(data)
    if data == nil or #data == 0 then return end

    -- Strip surrounding whitespace
    data = data:match("^%s*(.-)%s*$")
    local cmd = data:match("^(%S+)")
    if cmd == nil then return end

    if cmd == "CLICK" then
        local devId, cmdId, value =
            data:match("^CLICK%s+(%d+)%s+(%d+)%s+([%d%.%-%+]+)")
        if devId and cmdId and value then
            local ok, err = pcall(function()
                local dev = GetDevice(tonumber(devId))
                if dev and type(dev) == "userdata" then
                    dev:performClickableAction(tonumber(cmdId), tonumber(value))
                else
                    log.write("DISCO", log.WARNING,
                        "CLICK: GetDevice(" .. devId .. ") invalid")
                end
            end)
            if not ok then
                log.write("DISCO", log.WARNING,
                    "CLICK command error: " .. tostring(err))
            end
        else
            log.write("DISCO", log.WARNING,
                "Malformed CLICK command: [" .. data .. "]")
        end

    elseif cmd == "ARGS_RELOAD" then
        local lfs = require("lfs")
        local argPath = lfs.writedir() .. "Scripts\\Disco\\DiscoArguments.lua"
        local ok, err = pcall(dofile, argPath)
        if ok then
            -- Add any newly defined arguments to lastArgValues
            local dev0 = GetDevice(0)
            if dev0 and type(dev0) == "userdata" then
                for argNum, _ in pairs(DISCO_MONITORED_ARGS) do
                    if lastArgValues[argNum] == nil then
                        lastArgValues[argNum] =
                            dev0:get_argument_value(argNum) or 0.0
                    end
                end
            end
            log.write("DISCO", log.INFO,
                "DiscoArguments.lua reloaded (" ..
                tostring(#DISCO_MONITORED_ARGS or 0) .. " args monitored)")
        else
            log.write("DISCO", log.ERROR,
                "ARGS_RELOAD failed: " .. tostring(err))
        end

    elseif cmd == "DEBUG_DUMP" then
        discoDebugDump()

    elseif cmd == "PING" then
        -- No-op placeholder for future round-trip latency measurement
        return
    end
end

-- =============================================================================
-- SECTION 4 -- Debug utilities
-- =============================================================================

-- Dumps LoGetSelfData() fields and all non-zero argument values to dcs.log.
-- Trigger by sending "DEBUG_DUMP\n" to port 7780 from Disco.exe.
-- Use this to discover:
--   1. Which field of LoGetSelfData() contains the aircraft type string.
--   2. Which argument numbers change when a cockpit switch is operated
--      (prerequisite for filling in DiscoArguments.lua).
function discoDebugDump()
    log.write("DISCO", log.INFO, "=== DISCO DEBUG DUMP START ===")

    -- Dump LoGetSelfData table
    local sdOk, sd = pcall(LoGetSelfData)
    if sdOk and sd then
        for k, v in pairs(sd) do
            log.write("DISCO", log.INFO,
                "SelfData." .. tostring(k) .. " = " .. tostring(v))
        end
    else
        log.write("DISCO", log.INFO,
            "LoGetSelfData() returned nil or error")
    end

    -- Dump all non-zero argument values on device 0 (arguments 0-999)
    log.write("DISCO", log.INFO, "--- Device 0 non-zero arguments ---")
    local dev0 = GetDevice(0)
    if dev0 and type(dev0) == "userdata" then
        for i = 0, 999 do
            local v = dev0:get_argument_value(i)
            if v and math.abs(v) > 0.001 then
                log.write("DISCO", log.INFO,
                    "  arg[" .. i .. "] = " .. string.format("%.4f", v))
            end
        end
    else
        log.write("DISCO", log.INFO, "  GetDevice(0) unavailable")
    end

    -- Dump monitored arguments and their current values
    log.write("DISCO", log.INFO, "--- Monitored arguments ---")
    if DISCO_MONITORED_ARGS then
        local dev0b = GetDevice(0)
        for argNum, label in pairs(DISCO_MONITORED_ARGS) do
            local v = (dev0b and type(dev0b) == "userdata")
                       and dev0b:get_argument_value(argNum) or "N/A"
            log.write("DISCO", log.INFO,
                "  [" .. argNum .. "] " .. label ..
                " = " .. tostring(v))
        end
    end

    log.write("DISCO", log.INFO, "=== DISCO DEBUG DUMP END ===")
end
