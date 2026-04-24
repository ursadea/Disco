-- =============================================================================
-- Disco Flight Assistant -- DCS Export Plugin
-- Version: 3.0
-- Deploy to: Saved Games\DCS\Scripts\Disco\DiscoExport.lua
-- DO NOT EDIT argument numbers here -- edit DiscoArguments.lua instead.
--
-- Transport:
--   UDP via LuaSocket 2.0.2 (lua-socket.dll from DCS bin-mt/, loaded by absolute path)
--   Falls back to require("socket") if the absolute-path load fails.
--   OUT (DCS -> Disco.exe): 127.0.0.1:7779  (JSON telemetry, 20 Hz)
--   IN  (Disco.exe -> DCS): 127.0.0.1:7780  (command text, as-needed)
--
-- Coexistence:
--   Uses the standard Lua export chaining pattern.  Previous values of
--   LuaExport* globals are captured at module load time and called at the
--   end of each hook, so DCS-BIOS, Tacview, Helios, etc. all continue to
--   work alongside Disco.
--
-- Supported inbound commands:
--   CLICK <deviceId> <cmdId> <value>   -- performClickableAction
--   SETCMD <cmdId> <value>             -- LoSetCommand (abstract controls)
--   SETARG <argNum> <value>            -- Direct argument set on device 0
--   RADIO <devId> <freqHz>             -- Set radio frequency (e.g., RADIO 3 251000000)
--   WORLDOBJECTS <0|1>                 -- Enable/disable world object export
--   ARGS_RELOAD                        -- hot-reload DiscoArguments.lua
--   DEBUG_DUMP                         -- dump state to dcs.log
--   PING                               -- no-op (future latency probe)
-- =============================================================================

-- =============================================================================
-- SECTION 0 -- Chaining: capture previous export hooks before replacing them
-- =============================================================================

local PrevExport = {}
PrevExport.LuaExportStart             = LuaExportStart
PrevExport.LuaExportStop              = LuaExportStop
PrevExport.LuaExportBeforeNextFrame   = LuaExportBeforeNextFrame
PrevExport.LuaExportAfterNextFrame    = LuaExportAfterNextFrame

-- =============================================================================
-- SECTION 0b -- Configuration & state
-- =============================================================================

local DISCO_VERSION = "3.0"

-- Load LuaSocket for UDP transport.
--
-- DCS 2.9.x ships lua-socket.dll (LuaSocket 2.0.2, Lua 5.1 ABI) in bin-mt/.
-- The export scripting VM cannot load it via require("socket") because
-- package.cpath doesn't include bin-mt/ and the CRT forwarder DLLs that
-- lua-socket.dll depends on are not on the standard search path.
--
-- Fix: load lua-socket.dll by absolute path via package.loadlib.  The DLL is
-- already mapped into the DCS process (DCS loads it at startup), so Windows
-- reuses the existing mapping and all dependency resolution succeeds.
-- We register the result as both "socket.core" and "socket" so that the
-- socket.lua wrapper (which calls require("socket.core")) works correctly.
local socket
do
    -- lfs.currentdir() inside the export VM returns the DCS World installation
    -- root (e.g. "C:\Program Files\Eagle Dynamics\DCS World").
    local lfs = require("lfs")
    local dcsRoot = lfs.currentdir():gsub("/", "\\")
    local socketDllPath = dcsRoot .. "\\bin-mt\\lua-socket.dll"

    local loader, loadErr = package.loadlib(socketDllPath, "luaopen_socket_core")
    if loader then
        local core = loader()
        package.loaded["socket.core"] = core
        -- Load DCS's own socket.lua wrapper (Scripts/socket.lua).
        -- It calls require("socket.core"), which finds our pre-registered core.
        local socketLuaPath = dcsRoot .. "\\Scripts\\socket.lua"
        local ok, result = pcall(dofile, socketLuaPath)
        if ok then
            -- Old-style module() scripts return nil and set _G.socket instead.
            socket = result or _G.socket
            if socket then
                package.loaded["socket"] = socket
                log.write("DISCO", log.INFO,
                    "LuaSocket loaded from DCS bin-mt (via package.loadlib)")
            else
                log.write("DISCO", log.WARNING,
                    "socket.lua loaded but socket table is nil -- using core directly")
                socket = core
                package.loaded["socket"] = socket
            end
        else
            log.write("DISCO", log.WARNING,
                "socket.lua load failed: " .. tostring(result) ..
                " -- using socket.core directly")
            socket = core
            package.loaded["socket"] = socket
        end
    else
        log.write("DISCO", log.WARNING,
            "package.loadlib failed for " .. socketDllPath .. ": " .. tostring(loadErr) ..
            " -- falling back to require(\"socket\")")
        local ok2, result2 = pcall(require, "socket")
        if ok2 then
            socket = result2
        else
            log.write("DISCO", log.ERROR,
                "DiscoExport.lua: socket unavailable -- UDP transport disabled. " ..
                tostring(result2))
        end
    end
end

-- UDP endpoints
local DISCO_OUT_HOST     = "127.0.0.1"
local DISCO_OUT_PORT     = 7779      -- Disco listens here for telemetry
local DISCO_IN_PORT      = 7780      -- Disco sends commands here
local SEND_INTERVAL      = 0.05      -- 20Hz telemetry rate
local MAX_CMDS_PER_FRAME = 10        -- drain limit per frame

-- Runtime state
local udp_out         = nil
local udp_in          = nil
local last_send_time  = 0
local lastArgValues   = {}   -- [argNum] = float, last exported value
local frameCount      = 0
local worldObjectsEnabled = true  -- toggled by WORLDOBJECTS command

-- RWR CSV logging state
local rwrLogPath   = nil   -- cached absolute path to disco_rwr_log.csv
local rwrLogReady  = false -- true once the header row has been written
local rwrSeenCounts = {}   -- [sym] = max count seen this session; log only when exceeded

-- World objects cache (rate-limited to ~1Hz)
local lastWorldObjTime  = 0
local cachedContacts    = {}
local WORLD_OBJ_INTERVAL = 1.0  -- seconds between world object scans
local CONTACT_RANGE_NM   = 20.0 -- nautical miles (~37km)

-- =============================================================================
-- SECTION 1 -- Lifecycle callbacks (called by DCS)
-- =============================================================================

function LuaExportStart()
    -- Outbound socket: DCS -> Disco.exe telemetry
    local outOk, outErr = pcall(function()
        udp_out = socket.udp()
        udp_out:settimeout(0)
        udp_out:setpeername(DISCO_OUT_HOST, DISCO_OUT_PORT)
    end)
    if not outOk then
        log.write("DISCO", log.ERROR,
            "UDP send socket init failed: " .. tostring(outErr))
        udp_out = nil
    end

    -- Inbound socket: Disco.exe -> DCS commands
    local inOk, inErr = pcall(function()
        udp_in = socket.udp()
        udp_in:settimeout(0)
        udp_in:setsockname("127.0.0.1", DISCO_IN_PORT)
    end)
    if not inOk then
        log.write("DISCO", log.ERROR,
            "UDP recv socket init failed: " .. tostring(inErr))
        udp_in = nil
    end

    log.write("DISCO", log.INFO,
        "UDP transport initialized: OUT=127.0.0.1:" .. DISCO_OUT_PORT ..
        "  IN=*:" .. DISCO_IN_PORT)

    -- Load argument monitoring table
    local lfs = require("lfs")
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
        "Disco Export Plugin v" .. DISCO_VERSION .. " started (UDP mode)")

    -- Chain
    if PrevExport.LuaExportStart then pcall(PrevExport.LuaExportStart) end
end

-- Called after every simulation frame -- builds and sends the JSON packet
function LuaExportAfterNextFrame()
    if not udp_out then
        if PrevExport.LuaExportAfterNextFrame then
            pcall(PrevExport.LuaExportAfterNextFrame)
        end
        return
    end

    frameCount = frameCount + 1

    -- Rate limiting
    local now = LoGetModelTime() or 0
    if (now - last_send_time) < SEND_INTERVAL then
        if PrevExport.LuaExportAfterNextFrame then
            pcall(PrevExport.LuaExportAfterNextFrame)
        end
        return
    end
    last_send_time = now

    local packet = buildPacket(now)
    if packet then
        pcall(function() udp_out:send(packet) end)
    end

    -- Chain
    if PrevExport.LuaExportAfterNextFrame then
        pcall(PrevExport.LuaExportAfterNextFrame)
    end
end

-- Called before every simulation frame -- drains the inbound command queue
function LuaExportBeforeNextFrame()
    if not udp_in then
        if PrevExport.LuaExportBeforeNextFrame then
            pcall(PrevExport.LuaExportBeforeNextFrame)
        end
        return
    end

    -- Non-blocking drain -- process at most MAX_CMDS_PER_FRAME per frame
    for i = 1, MAX_CMDS_PER_FRAME do
        local data, err = udp_in:receive()
        if not data then
            break  -- no more data (EAGAIN / EWOULDBLOCK is normal)
        end
        pcall(function() processCommand(data) end)
    end

    -- Chain
    if PrevExport.LuaExportBeforeNextFrame then
        pcall(PrevExport.LuaExportBeforeNextFrame)
    end
end

function LuaExportStop()
    if udp_out then pcall(function() udp_out:close() end); udp_out = nil end
    if udp_in  then pcall(function() udp_in:close()  end); udp_in  = nil end

    log.write("DISCO", log.INFO, "Disco Export Plugin stopped.")

    -- Chain
    if PrevExport.LuaExportStop then pcall(PrevExport.LuaExportStop) end
end

-- =============================================================================
-- SECTION 2 -- Packet builder (nested JSON)
-- =============================================================================

-- Helper: safe call a Lo* function, return nil on failure
local function safeCall(fn, ...)
    local ok, result = pcall(fn, ...)
    if ok then return result end
    return nil
end

-- Helper: format a number to JSON with given precision
local function fmtNum(v, precision)
    if v == nil then return "0" end
    return string.format("%." .. (precision or 2) .. "f", v)
end

-- Helper: format a boolean to JSON
local function fmtBool(v)
    if v then return "true" end
    return "false"
end

-- =============================================================================
-- RWR CSV logging helpers
-- =============================================================================

local function getRwrLogPath()
    if not rwrLogPath then
        local lfs = require("lfs")
        rwrLogPath = lfs.writedir() .. "Logs\\disco_rwr_log.csv"
    end
    return rwrLogPath
end

local function ensureRwrLogHeader()
    if rwrLogReady then return end
    rwrLogReady = true
    local path = getRwrLogPath()
    local ok, f = pcall(io.open, path, "w")
    if ok and f then
        f:write("time,bearing,sym,contacts,launch,syms\n")
        f:close()
        log.write("DISCO", log.INFO, "RWR log created: " .. path)
    else
        log.write("DISCO", log.WARNING, "RWR log: could not create " .. path)
    end
end

local function appendRwrCSV(modelTime, bearing, sym, contacts, launch, allSyms)
    ensureRwrLogHeader()
    local path = getRwrLogPath()
    local ok, f = pcall(io.open, path, "a")
    if ok and f then
        f:write(string.format("%.3f,%d,%s,%d,%d,%s\n",
            modelTime,
            bearing,
            (sym ~= "" and sym or "?"),
            contacts,
            launch and 1 or 0,
            table.concat(allSyms, ";")
        ))
        f:close()
    end
end

-- =============================================================================
-- RWR parser — reads indicator 11 (F-4E ALR-46 RWR) and returns a JSON string
-- or nil if nothing useful is present.
--
-- Indicator 11 element layout (from alr46_page.lua):
--   UUID slot 1  : set_bearing text   → bearing to priority contact ("0"-"359")
--   UUID slot 2  : set_file text      → priority contact symbol ("2","6","H","M",…)
--   UUID slots   : rwr_priority_diamond / rwr_launch_circle
--                  (ceTexPoly — named, no value follows in list_indication)
--   UUID slots 3–20: move_contact 0–17 → each contact's symbol, or "" when unused
--                  (16 real contacts + 2 special symbol slots)
--
-- Emitted JSON:
--   ,"rwr":{"bearing":355,"launch":false,"priority":true,
--            "contacts":2,"type":6,"sym":"6","syms":["6","H"]}
-- =============================================================================

local function buildRwrJSON(modelTime)
    local ok, raw = pcall(list_indication, 11)
    if not ok or not raw or #raw == 0 then return nil end

    -- Collect all non-separator, non-empty lines as alternating key/value pairs.
    local fields = {}
    for line in raw:gmatch("[^\n]+") do
        line = line:match("^%s*(.-)%s*$")
        if line ~= "" and not line:match("^%-%-%-") then
            table.insert(fields, line)
        end
    end

    local bearing     = -1
    local launch      = false
    local priority    = false
    local prioritySym = ""     -- raw symbol string for priority contact (slot 2)
    local allSyms     = {}     -- all active contact symbols (raw strings)
    local uuidCount   = 0

    local i = 2  -- skip "base" at fields[1]
    while i <= #fields do
        local key = fields[i]
        local val = fields[i + 1] or ""
        i = i + 2

        -- Named texture elements — no value token follows; back up one.
        if key == "rwr_priority_diamond" then
            priority = true
            i = i - 1

        elseif key == "rwr_launch_circle" then
            i = i - 1

        elseif key:match("^{") then
            uuidCount = uuidCount + 1

            if uuidCount == 1 then
                -- set_bearing: bearing to priority contact
                local b = tonumber(val)
                if b then bearing = b end

            elseif uuidCount == 2 then
                -- set_file: priority contact symbol
                if val ~= "" and val ~= " " then
                    prioritySym = val
                    table.insert(allSyms, val)
                    if val == "M" then launch = true end
                end

            elseif uuidCount <= 20 then
                -- move_contact 0–17: individual contact symbols
                if val ~= "" and val ~= " " then
                    table.insert(allSyms, val)
                    if val == "M" then launch = true end
                end
            end
            -- uuidCount > 20: ceSimpleLineObject or other elements — ignore
        end
    end

    local contactCnt = #allSyms

    -- CSV: write a row only when a symbol appears more times than ever seen this session.
    if contactCnt > 0 then
        local currCounts = {}
        for _, s in ipairs(allSyms) do
            currCounts[s] = (currCounts[s] or 0) + 1
        end
        local hasNew = false
        for s, n in pairs(currCounts) do
            if n > (rwrSeenCounts[s] or 0) then
                hasNew = true
                break
            end
        end
        if hasNew then
            for s, n in pairs(currCounts) do
                if n > (rwrSeenCounts[s] or 0) then
                    rwrSeenCounts[s] = n
                end
            end
            appendRwrCSV(modelTime or 0, bearing, prioritySym, contactCnt, launch, allSyms)
        end
    end

    -- Build the "syms" JSON array (raw symbol strings).
    local symsJSON
    if contactCnt > 0 then
        local parts = {}
        for _, s in ipairs(allSyms) do
            table.insert(parts, '"' .. escapeJSON(s) .. '"')
        end
        symsJSON = '"syms":[' .. table.concat(parts, ",") .. "]"
    else
        symsJSON = '"syms":[]'
    end

    -- "type" kept for backward compatibility (tonumber of priority symbol, -1 if non-numeric).
    local threatType = tonumber(prioritySym) or -1

    return string.format(
        ',"rwr":{"bearing":%d,"launch":%s,"priority":%s,"contacts":%d,"type":%d,"sym":"%s",%s}',
        bearing,
        launch   and "true" or "false",
        priority and "true" or "false",
        contactCnt,
        threatType,
        escapeJSON(prioritySym),
        symsJSON
    )
end

-- Returns a nested JSON string for the current frame, or nil on error.
function buildPacket(modelTime)
    local ok, result = pcall(function()

        -- ── 2.1 Flight data (Lo* functions, all HF modules) ──────────────
        local ias    = safeCall(LoGetIndicatedAirSpeed) or 0
        local tas    = safeCall(LoGetTrueAirSpeed) or 0
        local mach   = safeCall(LoGetMachNumber) or 0
        local alt    = safeCall(LoGetAltitudeAboveSeaLevel) or 0
        local agl    = safeCall(LoGetAltitudeAboveGroundLevel) or 0
        local vs     = safeCall(LoGetVerticalVelocity) or 0
        local hdg    = safeCall(LoGetMagneticYaw) or 0
        local aoa    = safeCall(LoGetAngleOfAttack) or 0
        local accel  = safeCall(LoGetAccelerationUnits)
        local sideslip = safeCall(LoGetAngleOfSideSlip) or 0
        local slipBall = safeCall(LoGetSlipBallPosition) or 0

        -- Attitude (ADI)
        local pitch, bank, yaw = 0, 0, 0
        local adiResult = {safeCall(LoGetADIPitchBankYaw)}
        if adiResult[1] and adiResult[2] then
            pitch = adiResult[2] or 0
            bank  = adiResult[3] or 0
            yaw   = adiResult[4] or 0
        end

        -- Velocity vectors
        local vel  = safeCall(LoGetVectorVelocity) or {}
        local wvel = safeCall(LoGetVectorWindVelocity) or {}

        -- G forces
        local gx = (accel and accel.x) or 0
        local gy = (accel and accel.y) or 0
        local gz = (accel and accel.z) or 0

        -- ── 2.2 Engine data ──────────────────────────────────────────────
        local eng = safeCall(LoGetEngineInfo)
        local fuelInt, fuelExt = 0, 0
        local rpmL, rpmR = 0, 0
        local tempL, tempR = 0, 0
        local fuelFlowL, fuelFlowR = 0, 0
        local hydL, hydR = 0, 0
        if eng then
            fuelInt   = eng.fuel_internal or 0
            fuelExt   = eng.fuel_external or 0
            rpmL      = (eng.RPM and eng.RPM.left) or 0
            rpmR      = (eng.RPM and eng.RPM.right) or 0
            tempL     = (eng.Temperature and eng.Temperature.left) or 0
            tempR     = (eng.Temperature and eng.Temperature.right) or 0
            fuelFlowL = (eng.FuelConsumption and eng.FuelConsumption.left) or 0
            fuelFlowR = (eng.FuelConsumption and eng.FuelConsumption.right) or 0
            hydL      = (eng.HydraulicPressure and eng.HydraulicPressure.left) or 0
            hydR      = (eng.HydraulicPressure and eng.HydraulicPressure.right) or 0
        end

        -- ── 2.3 Navigation / HSI data ────────────────────────────────────
        local hsi = safeCall(LoGetControlPanel_HSI)
        local hsiHdg    = (hsi and hsi.Heading_raw) or 0
        local hsiCourse  = (hsi and hsi.Course) or 0
        local hsiBearing = (hsi and hsi.BearingPointer) or 0
        local hsiDev     = (hsi and hsi.CourseDeviation) or 0

        local nav = safeCall(LoGetNavigationInfo)
        local navMode = ""
        local navSub  = ""
        local acsMode = ""
        if nav then
            if nav.SystemMode then
                navMode = tostring(nav.SystemMode.master or "")
                navSub  = tostring(nav.SystemMode.submode or "")
            end
            if nav.ACS then
                acsMode = tostring(nav.ACS.mode or "")
            end
        end

        local glideDev   = safeCall(LoGetGlideDeviation) or 0
        local sideDev    = safeCall(LoGetSideDeviation) or 0
        local radarAlt   = safeCall(LoGetRadarAltimeter) or 0
        local baroPress  = safeCall(LoGetBasicAtmospherePressure) or 0

        -- Route info (current waypoint)
        local route = safeCall(LoGetRoute)
        local wpNum = 0
        local wpSpeedReq = 0
        local wpAction = ""
        if route and route.goto_point then
            wpNum      = route.goto_point.this_point_num or 0
            wpSpeedReq = route.goto_point.speed_req or 0
            wpAction   = tostring(route.goto_point.point_action or "")
        end

        -- ── 2.4 Mechanization ────────────────────────────────────────────
        local mech = safeCall(LoGetMechInfo)
        local gearVal = 0
        local flapsVal = 0
        local spdBrakeVal = 0
        local hookVal = 0
        local canopyVal = 0
        local elevL, elevR = 0, 0
        local ailL, ailR = 0, 0
        local rudPos = 0
        if mech then
            if mech.gear then gearVal = mech.gear.value or 0 end
            if mech.flaps then flapsVal = mech.flaps.value or 0 end
            if mech.speedbrakes then spdBrakeVal = mech.speedbrakes.value or 0 end
            if mech.hook then hookVal = mech.hook.value or 0 end
            if mech.canopy then canopyVal = mech.canopy.value or 0 end
            if mech.controlsurfaces then
                local cs = mech.controlsurfaces
                if cs.elevator then
                    elevL = cs.elevator.left or 0
                    elevR = cs.elevator.right or 0
                end
                if cs.eleron then
                    ailL = cs.eleron.left or 0
                    ailR = cs.eleron.right or 0
                end
                if cs.rudder then
                    rudPos = cs.rudder.left or 0
                end
            end
        end

        -- ── 2.5 Weapons & countermeasures ────────────────────────────────
        local payload = safeCall(LoGetPayloadInfo)
        local curStation = 0
        local cannonShells = 0
        if payload then
            curStation = payload.CurrentStation or 0
            if payload.Cannon then
                cannonShells = payload.Cannon.shells or 0
            end
        end

        local snares = safeCall(LoGetSnares)
        local chaffCount = 0
        local flareCount = 0
        if snares then
            chaffCount = snares.chaff or 0
            flareCount = snares.flare or 0
        end

        -- ── 2.6 Warnings & cautions ──────────────────────────────────────
        local mcp = safeCall(LoGetMCPState)
        local masterWarn  = false
        local apOn        = false
        local canopyOpen  = false
        local stallWarn   = false
        local gearFail    = false
        local radarFail   = false
        local leftEngFail = false
        local rightEngFail= false
        if mcp then
            masterWarn   = mcp.MasterWarning or false
            apOn         = mcp.AutopilotOn or false
            canopyOpen   = mcp.CanopyOpen or false
            stallWarn    = mcp.StallSignalization or false
            gearFail     = mcp.GearFailure or false
            radarFail    = mcp.RadarFailure or false
            leftEngFail  = mcp.LeftEngineFailure or false
            rightEngFail = mcp.RightEngineFailure or false
        end

        -- ── 2.7 Self data (position, identification) ─────────────────────
        local sd = safeCall(LoGetSelfData)
        local acType    = ""
        local unitName  = ""
        local groupName = ""
        local coalId    = 0
        local lat, lon  = 0, 0
        local radarOn   = false
        if sd then
            acType    = (type(sd.Type)=="string" and sd.Type~="" and sd.Type)
                     or tostring(sd.typeName or sd.UnitType or sd.Name or "")
            unitName  = tostring(sd.UnitName or "")
            groupName = tostring(sd.GroupName or "")
            coalId    = sd.CoalitionID or 0
            if sd.LatLongAlt then
                lat = sd.LatLongAlt.Lat or 0
                lon = sd.LatLongAlt.Long or 0
            end
            if sd.Flags then
                radarOn = sd.Flags.RadarActive or false
            end
        end

        -- Fallback aircraft type if empty
        if acType == "" then
            local pidOk, pid = pcall(LoGetPlayerPlaneId)
            if pidOk and pid and LoIsObjectExportAllowed and LoIsObjectExportAllowed() then
                local woOk, wo = pcall(LoGetWorldObjects)
                if woOk and wo and wo[pid] then
                    acType = wo[pid].Name or wo[pid].Type or ""
                end
            end
        end

        -- ── 2.8 World objects (aircraft within 20nm, rate-limited) ────────
        local contactsJSON = ""
        if modelTime - lastWorldObjTime >= WORLD_OBJ_INTERVAL then
            lastWorldObjTime = modelTime
            cachedContacts = collectContacts(sd)
        end
        if #cachedContacts > 0 then
            contactsJSON = ',"contacts":[' .. table.concat(cachedContacts, ",") .. ']'
        end

        -- ── 2.9 Argument delta collection ────────────────────────────────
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

        -- Build args JSON fragment
        local argsJSON = ""
        local hasArgs = false
        for _ in pairs(changedArgs) do hasArgs = true; break end
        if hasArgs then
            local parts = {}
            for k, v in pairs(changedArgs) do
                table.insert(parts, '"' .. k .. '":' .. fmtNum(v, 4))
            end
            argsJSON = ',"args":{' .. table.concat(parts, ",") .. "}"
        end

        -- ── 2.10 RWR ─────────────────────────────────────────────────────
        local rwrJSON = buildRwrJSON(modelTime) or ""

        -- ── 2.11 Assemble nested JSON ────────────────────────────────────
        return string.format(
            '{"t":%.3f,"ac":"%s",' ..
            '"flight":{' ..
                '"ias":%s,"tas":%s,"mach":%s,' ..
                '"alt":%s,"agl":%s,"vs":%s,' ..
                '"hdg":%s,"aoa":%s,"sideslip":%s,"slip_ball":%s,' ..
                '"pitch":%s,"bank":%s,"yaw":%s,' ..
                '"gx":%s,"gy":%s,"gz":%s,' ..
                '"vx":%s,"vy":%s,"vz":%s,' ..
                '"wx":%s,"wy":%s,"wz":%s' ..
            '},' ..
            '"nav":{' ..
                '"hsi_hdg":%s,"hsi_course":%s,"hsi_bearing":%s,"hsi_dev":%s,' ..
                '"glide_dev":%s,"side_dev":%s,' ..
                '"radar_alt":%s,"baro_mmhg":%s,' ..
                '"mode":"%s","submode":"%s","acs":"%s",' ..
                '"wp_num":%d,"wp_speed":%s,"wp_action":"%s"' ..
            '},' ..
            '"engine":{' ..
                '"rpm_l":%s,"rpm_r":%s,' ..
                '"temp_l":%s,"temp_r":%s,' ..
                '"fuel_flow_l":%s,"fuel_flow_r":%s,' ..
                '"hyd_l":%s,"hyd_r":%s,' ..
                '"fuel_int":%s,"fuel_ext":%s' ..
            '},' ..
            '"mech":{' ..
                '"gear":%s,"flaps":%s,"speedbrake":%s,' ..
                '"hook":%s,"canopy":%s,' ..
                '"elev_l":%s,"elev_r":%s,' ..
                '"ail_l":%s,"ail_r":%s,"rudder":%s' ..
            '},' ..
            '"weapons":{' ..
                '"station":%d,"cannon":%d,' ..
                '"chaff":%d,"flare":%d' ..
            '},' ..
            '"warnings":{' ..
                '"master_warn":%s,"ap_on":%s,' ..
                '"canopy_open":%s,"stall":%s,' ..
                '"gear_fail":%s,"radar_fail":%s,' ..
                '"eng_l_fail":%s,"eng_r_fail":%s' ..
            '},' ..
            '"position":{' ..
                '"lat":%s,"lon":%s,' ..
                '"unit":"%s","group":"%s",' ..
                '"coalition":%d,"radar_on":%s' ..
            '}' ..
            '%s%s%s}',  -- argsJSON, contactsJSON, rwrJSON
            modelTime,
            escapeJSON(acType),
            -- flight
            fmtNum(ias,2), fmtNum(tas,2), fmtNum(mach,4),
            fmtNum(alt,1), fmtNum(agl,1), fmtNum(vs,2),
            fmtNum(hdg,5), fmtNum(aoa,4), fmtNum(sideslip,4), fmtNum(slipBall,4),
            fmtNum(pitch,4), fmtNum(bank,4), fmtNum(yaw,4),
            fmtNum(gx,3), fmtNum(gy,3), fmtNum(gz,3),
            fmtNum(vel.x,2), fmtNum(vel.y,2), fmtNum(vel.z,2),
            fmtNum(wvel.x,2), fmtNum(wvel.y,2), fmtNum(wvel.z,2),
            -- nav
            fmtNum(hsiHdg,5), fmtNum(hsiCourse,5), fmtNum(hsiBearing,5), fmtNum(hsiDev,4),
            fmtNum(glideDev,4), fmtNum(sideDev,4),
            fmtNum(radarAlt,1), fmtNum(baroPress,1),
            escapeJSON(navMode), escapeJSON(navSub), escapeJSON(acsMode),
            wpNum, fmtNum(wpSpeedReq,1), escapeJSON(wpAction),
            -- engine
            fmtNum(rpmL,2), fmtNum(rpmR,2),
            fmtNum(tempL,1), fmtNum(tempR,1),
            fmtNum(fuelFlowL,4), fmtNum(fuelFlowR,4),
            fmtNum(hydL,1), fmtNum(hydR,1),
            fmtNum(fuelInt,1), fmtNum(fuelExt,1),
            -- mech
            fmtNum(gearVal,4), fmtNum(flapsVal,4), fmtNum(spdBrakeVal,4),
            fmtNum(hookVal,4), fmtNum(canopyVal,4),
            fmtNum(elevL,4), fmtNum(elevR,4),
            fmtNum(ailL,4), fmtNum(ailR,4), fmtNum(rudPos,4),
            -- weapons
            curStation, cannonShells,
            chaffCount, flareCount,
            -- warnings
            fmtBool(masterWarn), fmtBool(apOn),
            fmtBool(canopyOpen), fmtBool(stallWarn),
            fmtBool(gearFail), fmtBool(radarFail),
            fmtBool(leftEngFail), fmtBool(rightEngFail),
            -- position
            fmtNum(lat,6), fmtNum(lon,6),
            escapeJSON(unitName), escapeJSON(groupName),
            coalId, fmtBool(radarOn),
            -- args, contacts, rwr
            argsJSON,
            contactsJSON,
            rwrJSON
        )
    end)

    if ok then
        return result
    else
        log.write("DISCO", log.WARNING, "buildPacket error: " .. tostring(result))
        return nil
    end
end

-- =============================================================================
-- SECTION 2b -- World objects collection (aircraft within 20nm)
-- =============================================================================

-- Collect nearby aircraft contacts for situational awareness.
-- Returns a table of JSON strings (one per contact).
function collectContacts(selfData)
    local contacts = {}

    -- Check if world object export is enabled by Disco
    if not worldObjectsEnabled then return contacts end

    -- Only works when object export is allowed (SP or server permission)
    if not LoIsObjectExportAllowed then return contacts end
    if not LoIsObjectExportAllowed() then return contacts end

    -- Get own position for range calculation
    local ownLat, ownLon = 0, 0
    if selfData and selfData.LatLongAlt then
        ownLat = selfData.LatLongAlt.Lat or 0
        ownLon = selfData.LatLongAlt.Long or 0
    end
    if ownLat == 0 and ownLon == 0 then return contacts end

    local ok, objects = pcall(LoGetWorldObjects, "units")
    if not ok or not objects then return contacts end

    local rangeLimitM = CONTACT_RANGE_NM * 1852.0  -- nm to meters

    for id, obj in pairs(objects) do
        -- Filter: aircraft only (level1 == 1)
        local isAircraft = false
        if obj.Type and obj.Type.level1 == 1 then
            isAircraft = true
        end

        if isAircraft and obj.LatLongAlt then
            -- Simple flat-earth distance (good enough for 20nm)
            local dlat = (obj.LatLongAlt.Lat - ownLat) * 111320.0  -- ~meters per degree
            local dlon = (obj.LatLongAlt.Long - ownLon) * 111320.0 * math.cos(math.rad(ownLat))
            local dist = math.sqrt(dlat * dlat + dlon * dlon)

            if dist <= rangeLimitM then
                local name = tostring(obj.UnitName or obj.Name or "")
                local coal = obj.CoalitionID or 0
                local heading = obj.Heading or 0
                local alt = obj.LatLongAlt.Alt or 0
                local lat = obj.LatLongAlt.Lat or 0
                local lon = obj.LatLongAlt.Long or 0

                table.insert(contacts, string.format(
                    '{"id":%d,"name":"%s","coal":%d,"hdg":%s,"alt":%s,"lat":%s,"lon":%s,"dist":%s}',
                    id, escapeJSON(name), coal,
                    fmtNum(heading,4), fmtNum(alt,1),
                    fmtNum(lat,6), fmtNum(lon,6), fmtNum(dist,0)
                ))

                -- Cap at 20 contacts to limit packet size
                if #contacts >= 20 then break end
            end
        end
    end

    return contacts
end

-- =============================================================================
-- SECTION 3 -- Inbound command processing
-- =============================================================================

-- Command wire format from Disco.exe:
--   "CLICK <deviceId> <cmdId> <value>\n"   -> performClickableAction
--   "SETCMD <cmdId> <value>\n"              -> LoSetCommand (abstract controls)
--   "SETARG <argNum> <value>\n"             -> direct argument set on device 0
--   "ARGS_RELOAD\n"                         -> hot-reload DiscoArguments.lua
--   "DEBUG_DUMP\n"                          -> write state to dcs.log
--   "PING\n"                                -> no-op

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
            local devIdNum = tonumber(devId)
            local cmdIdNum = tonumber(cmdId)
            local valueNum = tonumber(value)
            local ok, err = pcall(function()
                log.write("DISCO", log.INFO,
                    "CLICK dev=" .. devIdNum .. " cmd=" .. cmdIdNum .. " val=" .. valueNum)

                local clicked = false

                -- Primary: GetDevice(devId):performClickableAction(cmd, val)
                -- This is the proven working pattern in the export VM.
                local dev = GetDevice(devIdNum)
                local devType = type(dev)
                if dev and devType ~= "number" then
                    dev:performClickableAction(cmdIdNum, valueNum)
                    log.write("DISCO", log.INFO,
                        "CLICK OK GetDevice(" .. devIdNum .. ")")
                    clicked = true
                else
                    log.write("DISCO", log.WARNING,
                        "CLICK GetDevice(" .. devIdNum .. ") returned " .. devType .. " - trying device 0 proxy")
                end

                -- Fallback: device 0 is always available and proxies clicks
                -- to the correct cockpit device in some Heatblur modules.
                if not clicked then
                    local dev0 = GetDevice(0)
                    if dev0 and type(dev0) ~= "number" then
                        dev0:performClickableAction(cmdIdNum, valueNum)
                        log.write("DISCO", log.INFO,
                            "CLICK OK GetDevice(0) proxy cmd=" .. cmdIdNum)
                        clicked = true
                    else
                        log.write("DISCO", log.WARNING,
                            "CLICK GetDevice(0) also unavailable - type=" .. type(dev0))
                    end
                end

                if not clicked then
                    log.write("DISCO", log.WARNING,
                        "CLICK FAILED dev=" .. devIdNum .. " cmd=" .. cmdIdNum)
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

    elseif cmd == "SETCMD" then
        local cmdId, value = data:match("^SETCMD%s+(%d+)%s+([%d%.%-%+]+)")
        if cmdId then
            local ok, err = pcall(function()
                LoSetCommand(tonumber(cmdId), tonumber(value or 1.0))
            end)
            if not ok then
                log.write("DISCO", log.WARNING,
                    "SETCMD command error: " .. tostring(err))
            end
        else
            log.write("DISCO", log.WARNING,
                "Malformed SETCMD command: [" .. data .. "]")
        end

    elseif cmd == "SETARG" then
        local argNum, value = data:match("^SETARG%s+(%d+)%s+([%d%.%-%+]+)")
        if argNum and value then
            local ok, err = pcall(function()
                local dev = GetDevice(0)
                if dev and type(dev) == "userdata" then
                    dev:set_argument_value(tonumber(argNum), tonumber(value))
                end
            end)
            if not ok then
                log.write("DISCO", log.WARNING,
                    "SETARG command error: " .. tostring(err))
            end
        else
            log.write("DISCO", log.WARNING,
                "Malformed SETARG command: [" .. data .. "]")
        end

    elseif cmd == "RADIO" then
        local devId, freq = data:match("^RADIO%s+(%d+)%s+(%d+)")
        if devId and freq then
            local ok, err = pcall(function()
                local dev = GetDevice(tonumber(devId))
                if dev and type(dev) == "userdata" then
                    dev:set_frequency(tonumber(freq))
                    log.write("DISCO", log.INFO,
                        "RADIO: device " .. devId .. " set to " .. freq .. " Hz")
                else
                    log.write("DISCO", log.WARNING,
                        "RADIO: GetDevice(" .. devId .. ") invalid")
                end
            end)
            if not ok then
                log.write("DISCO", log.WARNING,
                    "RADIO command error: " .. tostring(err))
            end
        else
            log.write("DISCO", log.WARNING,
                "Malformed RADIO command: [" .. data .. "]")
        end

    elseif cmd == "WORLDOBJECTS" then
        local state = data:match("^WORLDOBJECTS%s+(%d+)")
        if state then
            worldObjectsEnabled = (tonumber(state) ~= 0)
            log.write("DISCO", log.INFO,
                "WORLDOBJECTS: " .. (worldObjectsEnabled and "enabled" or "disabled"))
        else
            log.write("DISCO", log.WARNING,
                "Malformed WORLDOBJECTS command: [" .. data .. "]")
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

    elseif cmd == "INDICATOR_SCAN" then
        scanIndicators()

    elseif cmd == "RWR_DUMP" then
        dumpRWRIndicator()

    elseif cmd == "PING" then
        -- No-op placeholder for future round-trip latency measurement
        return
    end
end

-- =============================================================================
-- SECTION 4b -- Indicator scanner (for discovering RWR indicator_id)
-- =============================================================================

-- Scan indicator IDs 0-30 and log any non-empty content.
-- Call via: send "INDICATOR_SCAN\n" to port 7780
function scanIndicators()
    log.write("DISCO", log.INFO, "=== INDICATOR SCAN START ===")
    for i = 0, 30 do
        local ok, result = pcall(list_indication, i)
        if ok and result and #result > 0 then
            log.write("DISCO", log.INFO, "indicator[" .. i .. "]: " .. result:sub(1, 500))
        end
    end
    log.write("DISCO", log.INFO, "=== INDICATOR SCAN END ===")
end

-- Dump full content of a single indicator in 1000-char chunks.
-- Triggered by "RWR_DUMP\n" (hardcoded to indicator 11).
function dumpRWRIndicator()
    local id = 11
    local ok, result = pcall(list_indication, id)
    if not ok or not result then
        log.write("DISCO", log.WARNING, "RWR_DUMP: list_indication(" .. id .. ") failed")
        return
    end
    local total = #result
    log.write("DISCO", log.INFO, "=== RWR_DUMP indicator[" .. id .. "] len=" .. total .. " ===")
    local chunk = 1000
    for pos = 1, total, chunk do
        log.write("DISCO", log.INFO, "RWR[" .. pos .. "]: " .. result:sub(pos, pos + chunk - 1))
    end
    log.write("DISCO", log.INFO, "=== RWR_DUMP END ===")
end

-- =============================================================================
-- SECTION 4 -- Debug utilities
-- =============================================================================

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

    -- Dump engine info
    log.write("DISCO", log.INFO, "--- Engine Info ---")
    local engOk, eng = pcall(LoGetEngineInfo)
    if engOk and eng then
        log.write("DISCO", log.INFO, "  RPM L=" .. tostring((eng.RPM or {}).left or "nil")
            .. " R=" .. tostring((eng.RPM or {}).right or "nil"))
        log.write("DISCO", log.INFO, "  Fuel int=" .. tostring(eng.fuel_internal or "nil")
            .. " ext=" .. tostring(eng.fuel_external or "nil"))
    end

    -- Dump mechanization
    log.write("DISCO", log.INFO, "--- Mechanization ---")
    local mechOk, mech = pcall(LoGetMechInfo)
    if mechOk and mech then
        if mech.gear then log.write("DISCO", log.INFO, "  Gear: " .. tostring(mech.gear.value or "nil")) end
        if mech.flaps then log.write("DISCO", log.INFO, "  Flaps: " .. tostring(mech.flaps.value or "nil")) end
        if mech.speedbrakes then log.write("DISCO", log.INFO, "  Speedbrake: " .. tostring(mech.speedbrakes.value or "nil")) end
        if mech.hook then log.write("DISCO", log.INFO, "  Hook: " .. tostring(mech.hook.value or "nil")) end
        if mech.canopy then log.write("DISCO", log.INFO, "  Canopy: " .. tostring(mech.canopy.value or "nil")) end
    end

    -- Dump HSI
    log.write("DISCO", log.INFO, "--- HSI ---")
    local hsiOk, hsi = pcall(LoGetControlPanel_HSI)
    if hsiOk and hsi then
        for k, v in pairs(hsi) do
            log.write("DISCO", log.INFO, "  HSI." .. tostring(k) .. " = " .. tostring(v))
        end
    end

    -- Dump navigation info
    log.write("DISCO", log.INFO, "--- Navigation ---")
    local navOk, nav = pcall(LoGetNavigationInfo)
    if navOk and nav then
        if nav.SystemMode then
            log.write("DISCO", log.INFO, "  Mode: " .. tostring(nav.SystemMode.master or "nil")
                .. " / " .. tostring(nav.SystemMode.submode or "nil"))
        end
        if nav.ACS then
            log.write("DISCO", log.INFO, "  ACS: " .. tostring(nav.ACS.mode or "nil"))
        end
    end

    -- Dump MCP warnings
    log.write("DISCO", log.INFO, "--- MCP Warnings ---")
    local mcpOk, mcp = pcall(LoGetMCPState)
    if mcpOk and mcp then
        for k, v in pairs(mcp) do
            if v then log.write("DISCO", log.INFO, "  " .. tostring(k) .. " = TRUE") end
        end
    end

    -- Dump payload
    log.write("DISCO", log.INFO, "--- Payload ---")
    local payOk, pay = pcall(LoGetPayloadInfo)
    if payOk and pay then
        log.write("DISCO", log.INFO, "  CurrentStation: " .. tostring(pay.CurrentStation or "nil"))
        if pay.Cannon then
            log.write("DISCO", log.INFO, "  Cannon shells: " .. tostring(pay.Cannon.shells or "nil"))
        end
    end

    -- Dump countermeasures
    local snOk, sn = pcall(LoGetSnares)
    if snOk and sn then
        log.write("DISCO", log.INFO, "  Chaff: " .. tostring(sn.chaff or "nil")
            .. " Flare: " .. tostring(sn.flare or "nil"))
    end

    log.write("DISCO", log.INFO, "=== DISCO DEBUG DUMP END ===")
end
