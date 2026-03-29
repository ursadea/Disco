-- =============================================================================
-- Disco Flight Assistant -- Argument Discovery Utility
-- Version: 2.0
-- Deploy to: Saved Games\DCS\Scripts\Disco\DiscoDiscovery.lua
--
-- USAGE: Load this file in DCS Lua console (Witchcraft or similar) then call:
--   disco_scan_baseline()  -- take a snapshot of all argument values
--   -- flip a switch in the cockpit --
--   disco_scan_delta()     -- show what changed
--
-- Other commands:
--   disco_scan_all()           -- dump all active arguments (non-zero)
--   disco_scan_range(0, 999)   -- scan specific range
--   disco_scan_device(devId)   -- scan arguments on specific device
--   disco_click(devId, cmdId, value) -- test a clickable action
--   disco_dump_selfdata()      -- dump LoGetSelfData fields
--   disco_dump_all_lo()        -- dump all Lo* function results
--   disco_export_args()        -- output discovered args as DiscoArguments.lua fragment
-- =============================================================================

_DISCO_BASELINE = {}
_DISCO_DISCOVERED = {}  -- [argNum] = {label, lastValue, minVal, maxVal, changed}

-- =============================================================================
-- SECTION 1 -- Argument scanning (device 0)
-- =============================================================================

-- Take a snapshot of all non-zero argument values on device 0.
-- Call this before flipping a switch.
function disco_scan_baseline()
    _DISCO_BASELINE = {}
    local count = 0
    local dev0 = GetDevice(0)
    if not dev0 or type(dev0) ~= "userdata" then
        print("[Disco] ERROR: GetDevice(0) unavailable")
        return
    end

    for i = 0, 999 do
        local ok, v = pcall(function() return dev0:get_argument_value(i) end)
        if ok and v and math.abs(v) > 0.001 then
            _DISCO_BASELINE[i] = v
            count = count + 1
        end
    end
    print("[Disco] Baseline captured: " .. count .. " active arguments")
    print("[Disco] Now flip a switch in the cockpit, then run disco_scan_delta()")
end

-- Compare current argument values against the baseline.
-- Shows which arguments changed (these are the ones you want to monitor).
-- Also tracks discovered arguments for later export.
function disco_scan_delta()
    if not next(_DISCO_BASELINE) then
        print("[Disco] ERROR: No baseline captured. Run disco_scan_baseline() first.")
        return
    end

    local dev0 = GetDevice(0)
    if not dev0 or type(dev0) ~= "userdata" then
        print("[Disco] ERROR: GetDevice(0) unavailable")
        return
    end

    local changes = 0
    for i = 0, 999 do
        local ok, v = pcall(function() return dev0:get_argument_value(i) end)
        if ok and v then
            local b = _DISCO_BASELINE[i]
            if b == nil and math.abs(v) > 0.005 then
                print("[Disco] NEW arg[" .. i .. "]: nil -> " .. string.format("%.4f", v))
                _DISCO_DISCOVERED[i] = {
                    label = "discovered_arg_" .. i,
                    lastValue = v,
                    minVal = 0,
                    maxVal = v,
                    changed = true
                }
                changes = changes + 1
            elseif b ~= nil and math.abs(v - b) > 0.005 then
                print("[Disco] CHANGED arg[" .. i .. "]: " ..
                    string.format("%.4f", b) .. " -> " .. string.format("%.4f", v) ..
                    "  (delta: " .. string.format("%.4f", v - b) .. ")")
                if not _DISCO_DISCOVERED[i] then
                    _DISCO_DISCOVERED[i] = {
                        label = "discovered_arg_" .. i,
                        lastValue = v,
                        minVal = math.min(b, v),
                        maxVal = math.max(b, v),
                        changed = true
                    }
                else
                    local d = _DISCO_DISCOVERED[i]
                    d.lastValue = v
                    d.minVal = math.min(d.minVal, v)
                    d.maxVal = math.max(d.maxVal, v)
                    d.changed = true
                end
                changes = changes + 1
            end
        end
    end

    if changes == 0 then
        print("[Disco] No changes detected. Did you flip a switch?")
    else
        print("[Disco] " .. changes .. " argument(s) changed.")
        print("[Disco] Run disco_export_args() when done to generate DiscoArguments.lua fragment")
    end
end

-- Dump all active (non-zero) argument values on device 0.
function disco_scan_all()
    local dev0 = GetDevice(0)
    if not dev0 or type(dev0) ~= "userdata" then
        print("[Disco] ERROR: GetDevice(0) unavailable")
        return
    end

    print("[Disco] === All active arguments on device 0 ===")
    local count = 0
    for i = 0, 999 do
        local ok, v = pcall(function() return dev0:get_argument_value(i) end)
        if ok and v and math.abs(v) > 0.001 then
            print("  arg[" .. i .. "] = " .. string.format("%.4f", v))
            count = count + 1
        end
    end
    print("[Disco] " .. count .. " active arguments found")
end

-- Scan a specific range of arguments.
function disco_scan_range(startArg, endArg)
    local dev0 = GetDevice(0)
    if not dev0 or type(dev0) ~= "userdata" then
        print("[Disco] ERROR: GetDevice(0) unavailable")
        return
    end

    print("[Disco] === Scanning arguments " .. startArg .. " to " .. endArg .. " ===")
    local count = 0
    for i = startArg, endArg do
        local ok, v = pcall(function() return dev0:get_argument_value(i) end)
        if ok and v and math.abs(v) > 0.001 then
            print("  arg[" .. i .. "] = " .. string.format("%.4f", v))
            count = count + 1
        end
    end
    print("[Disco] " .. count .. " active arguments in range")
end

-- Scan arguments on a specific device ID.
function disco_scan_device(devId)
    local dev = GetDevice(devId)
    if not dev or type(dev) ~= "userdata" then
        print("[Disco] ERROR: GetDevice(" .. devId .. ") unavailable")
        return
    end

    print("[Disco] === Scanning device " .. devId .. " ===")
    local count = 0
    for i = 0, 999 do
        local ok, v = pcall(function() return dev:get_argument_value(i) end)
        if ok and v and math.abs(v) > 0.001 then
            print("  dev[" .. devId .. "] arg[" .. i .. "] = " .. string.format("%.4f", v))
            count = count + 1
        end
    end
    print("[Disco] " .. count .. " active arguments on device " .. devId)
end

-- Scan ALL devices (0-99) for active arguments.
-- Useful for finding which device ID a control belongs to.
function disco_scan_all_devices()
    print("[Disco] === Scanning all devices 0-99 ===")
    local totalFound = 0
    for devId = 0, 99 do
        local ok, dev = pcall(function() return GetDevice(devId) end)
        if ok and dev and type(dev) == "userdata" then
            local devCount = 0
            for i = 0, 999 do
                local ok2, v = pcall(function() return dev:get_argument_value(i) end)
                if ok2 and v and math.abs(v) > 0.001 then
                    if devCount == 0 then
                        print("")
                        print("[Disco] Device " .. devId .. ":")
                    end
                    print("    arg[" .. i .. "] = " .. string.format("%.4f", v))
                    devCount = devCount + 1
                    totalFound = totalFound + 1
                end
            end
            if devCount > 0 then
                print("    (" .. devCount .. " active arguments)")
            end
        end
    end
    print("")
    print("[Disco] Total: " .. totalFound .. " active arguments across all devices")
end

-- =============================================================================
-- SECTION 2 -- Clickable action testing
-- =============================================================================

-- Test a clickable action directly.
-- Usage: disco_click(3, 3011, 1.0)  -- device 3, command 3011, value 1.0
function disco_click(devId, cmdId, value)
    value = value or 1.0
    print("[Disco] Testing click: device=" .. devId .. " cmd=" .. cmdId .. " value=" .. value)
    local ok, err = pcall(function()
        local dev = GetDevice(devId)
        if dev and type(dev) == "userdata" then
            dev:performClickableAction(cmdId, value)
            print("[Disco] Click executed successfully")
        else
            print("[Disco] ERROR: GetDevice(" .. devId .. ") invalid")
        end
    end)
    if not ok then
        print("[Disco] ERROR: " .. tostring(err))
    end
end

-- Test LoSetCommand directly.
-- Usage: disco_setcmd(68, 1)  -- toggle gear
function disco_setcmd(cmdId, value)
    value = value or 1.0
    print("[Disco] Testing LoSetCommand: cmd=" .. cmdId .. " value=" .. value)
    local ok, err = pcall(function()
        LoSetCommand(cmdId, value)
        print("[Disco] LoSetCommand executed successfully")
    end)
    if not ok then
        print("[Disco] ERROR: " .. tostring(err))
    end
end

-- =============================================================================
-- SECTION 3 -- DCS data dumpers
-- =============================================================================

-- Dump all LoGetSelfData() fields.
function disco_dump_selfdata()
    print("[Disco] === LoGetSelfData() ===")
    local ok, sd = pcall(LoGetSelfData)
    if ok and sd then
        for k, v in pairs(sd) do
            if type(v) == "table" then
                print("  " .. tostring(k) .. ":")
                for k2, v2 in pairs(v) do
                    print("    " .. tostring(k2) .. " = " .. tostring(v2))
                end
            else
                print("  " .. tostring(k) .. " = " .. tostring(v))
            end
        end
    else
        print("  (returned nil or error)")
    end
end

-- Dump results of all available Lo* functions.
function disco_dump_all_lo()
    print("[Disco] === All Lo* Function Results ===")

    local funcs = {
        {"LoGetModelTime", LoGetModelTime},
        {"LoGetMissionStartTime", LoGetMissionStartTime},
        {"LoGetPilotName", LoGetPilotName},
        {"LoGetIndicatedAirSpeed", LoGetIndicatedAirSpeed},
        {"LoGetTrueAirSpeed", LoGetTrueAirSpeed},
        {"LoGetMachNumber", LoGetMachNumber},
        {"LoGetAltitudeAboveSeaLevel", LoGetAltitudeAboveSeaLevel},
        {"LoGetAltitudeAboveGroundLevel", LoGetAltitudeAboveGroundLevel},
        {"LoGetVerticalVelocity", LoGetVerticalVelocity},
        {"LoGetAngleOfAttack", LoGetAngleOfAttack},
        {"LoGetAngleOfSideSlip", LoGetAngleOfSideSlip},
        {"LoGetSlipBallPosition", LoGetSlipBallPosition},
        {"LoGetMagneticYaw", LoGetMagneticYaw},
        {"LoGetRadarAltimeter", LoGetRadarAltimeter},
        {"LoGetBasicAtmospherePressure", LoGetBasicAtmospherePressure},
        {"LoGetGlideDeviation", LoGetGlideDeviation},
        {"LoGetSideDeviation", LoGetSideDeviation},
    }

    for _, f in ipairs(funcs) do
        local name, fn = f[1], f[2]
        if fn then
            local ok, v = pcall(fn)
            if ok then
                if type(v) == "number" then
                    print("  " .. name .. "() = " .. string.format("%.6f", v))
                else
                    print("  " .. name .. "() = " .. tostring(v))
                end
            else
                print("  " .. name .. "() = ERROR: " .. tostring(v))
            end
        else
            print("  " .. name .. "() = (not available)")
        end
    end

    -- Multi-return functions
    print("")
    print("  --- Multi-return functions ---")

    local adiOk, pitch, bank, yaw = pcall(LoGetADIPitchBankYaw)
    if adiOk then
        print("  LoGetADIPitchBankYaw() = pitch=" .. string.format("%.4f", pitch or 0)
            .. " bank=" .. string.format("%.4f", bank or 0)
            .. " yaw=" .. string.format("%.4f", yaw or 0))
    else
        print("  LoGetADIPitchBankYaw() = ERROR")
    end

    local accelOk, accel = pcall(LoGetAccelerationUnits)
    if accelOk and accel then
        print("  LoGetAccelerationUnits() = x=" .. string.format("%.4f", accel.x or 0)
            .. " y=" .. string.format("%.4f", accel.y or 0)
            .. " z=" .. string.format("%.4f", accel.z or 0))
    else
        print("  LoGetAccelerationUnits() = ERROR")
    end

    -- Table-returning functions
    print("")
    print("  --- Table-returning functions ---")

    local engOk, eng = pcall(LoGetEngineInfo)
    if engOk and eng then
        print("  LoGetEngineInfo():")
        print("    RPM: L=" .. tostring((eng.RPM or {}).left or "nil")
            .. " R=" .. tostring((eng.RPM or {}).right or "nil"))
        print("    Temp: L=" .. tostring((eng.Temperature or {}).left or "nil")
            .. " R=" .. tostring((eng.Temperature or {}).right or "nil"))
        print("    Fuel int=" .. tostring(eng.fuel_internal or "nil")
            .. " ext=" .. tostring(eng.fuel_external or "nil"))
        print("    Fuel flow: L=" .. tostring((eng.FuelConsumption or {}).left or "nil")
            .. " R=" .. tostring((eng.FuelConsumption or {}).right or "nil"))
    else
        print("  LoGetEngineInfo() = ERROR or nil")
    end

    local hsiOk, hsi = pcall(LoGetControlPanel_HSI)
    if hsiOk and hsi then
        print("  LoGetControlPanel_HSI():")
        for k, v in pairs(hsi) do
            print("    " .. tostring(k) .. " = " .. tostring(v))
        end
    else
        print("  LoGetControlPanel_HSI() = ERROR or nil")
    end

    local navOk, nav = pcall(LoGetNavigationInfo)
    if navOk and nav then
        print("  LoGetNavigationInfo():")
        if nav.SystemMode then
            print("    Mode: " .. tostring(nav.SystemMode.master or "nil")
                .. " / " .. tostring(nav.SystemMode.submode or "nil"))
        end
        if nav.ACS then
            print("    ACS: " .. tostring(nav.ACS.mode or "nil")
                .. " autothrust=" .. tostring(nav.ACS.autothrust or "nil"))
        end
    else
        print("  LoGetNavigationInfo() = ERROR or nil")
    end

    local mechOk, mech = pcall(LoGetMechInfo)
    if mechOk and mech then
        print("  LoGetMechInfo():")
        if mech.gear then print("    gear.value = " .. tostring(mech.gear.value or "nil")) end
        if mech.flaps then print("    flaps.value = " .. tostring(mech.flaps.value or "nil")) end
        if mech.speedbrakes then print("    speedbrakes.value = " .. tostring(mech.speedbrakes.value or "nil")) end
        if mech.hook then print("    hook.value = " .. tostring(mech.hook.value or "nil")) end
        if mech.canopy then print("    canopy.value = " .. tostring(mech.canopy.value or "nil")) end
    else
        print("  LoGetMechInfo() = ERROR or nil")
    end

    local mcpOk, mcp = pcall(LoGetMCPState)
    if mcpOk and mcp then
        print("  LoGetMCPState() [true values only]:")
        local any = false
        for k, v in pairs(mcp) do
            if v then
                print("    " .. tostring(k) .. " = true")
                any = true
            end
        end
        if not any then print("    (none)") end
    else
        print("  LoGetMCPState() = ERROR or nil")
    end

    local payOk, pay = pcall(LoGetPayloadInfo)
    if payOk and pay then
        print("  LoGetPayloadInfo():")
        print("    CurrentStation: " .. tostring(pay.CurrentStation or "nil"))
        if pay.Cannon then
            print("    Cannon shells: " .. tostring(pay.Cannon.shells or "nil"))
        end
    else
        print("  LoGetPayloadInfo() = ERROR or nil")
    end

    local snOk, sn = pcall(LoGetSnares)
    if snOk and sn then
        print("  LoGetSnares() = chaff=" .. tostring(sn.chaff or "nil")
            .. " flare=" .. tostring(sn.flare or "nil"))
    else
        print("  LoGetSnares() = ERROR or nil")
    end

    local velOk, vel = pcall(LoGetVectorVelocity)
    if velOk and vel then
        print("  LoGetVectorVelocity() = x=" .. string.format("%.2f", vel.x or 0)
            .. " y=" .. string.format("%.2f", vel.y or 0)
            .. " z=" .. string.format("%.2f", vel.z or 0))
    else
        print("  LoGetVectorVelocity() = ERROR or nil")
    end

    local wvelOk, wvel = pcall(LoGetVectorWindVelocity)
    if wvelOk and wvel then
        print("  LoGetVectorWindVelocity() = x=" .. string.format("%.2f", wvel.x or 0)
            .. " y=" .. string.format("%.2f", wvel.y or 0)
            .. " z=" .. string.format("%.2f", wvel.z or 0))
    else
        print("  LoGetVectorWindVelocity() = ERROR or nil")
    end

    local routeOk, route = pcall(LoGetRoute)
    if routeOk and route and route.goto_point then
        print("  LoGetRoute().goto_point:")
        print("    waypoint: " .. tostring(route.goto_point.this_point_num or "nil"))
        print("    action: " .. tostring(route.goto_point.point_action or "nil"))
        print("    speed_req: " .. tostring(route.goto_point.speed_req or "nil"))
    else
        print("  LoGetRoute() = ERROR or nil")
    end

    -- Export permission checks
    print("")
    print("  --- Export permissions ---")
    if LoIsOwnshipExportAllowed then
        print("  LoIsOwnshipExportAllowed() = " .. tostring(LoIsOwnshipExportAllowed()))
    end
    if LoIsSensorExportAllowed then
        print("  LoIsSensorExportAllowed() = " .. tostring(LoIsSensorExportAllowed()))
    end
    if LoIsObjectExportAllowed then
        print("  LoIsObjectExportAllowed() = " .. tostring(LoIsObjectExportAllowed()))
    end

    local verOk, ver = pcall(LoGetVersionInfo)
    if verOk and ver then
        print("")
        print("  --- DCS Version ---")
        print("  ProductName: " .. tostring(ver.ProductName or "nil"))
        if ver.FileVersion then
            print("  FileVersion: " .. table.concat({
                ver.FileVersion.major or 0,
                ver.FileVersion.minor or 0,
                ver.FileVersion.build or 0
            }, "."))
        end
    end
end

-- =============================================================================
-- SECTION 4 -- Export discovered arguments
-- =============================================================================

-- Output all discovered arguments as a DiscoArguments.lua fragment.
-- Copy this output and paste it into DiscoArguments.lua.
function disco_export_args()
    if not next(_DISCO_DISCOVERED) then
        print("[Disco] No arguments discovered yet. Run disco_scan_baseline/delta first.")
        return
    end

    print("")
    print("[Disco] === DiscoArguments.lua Fragment ===")
    print("[Disco] Copy the lines below into DiscoArguments.lua:")
    print("")
    print("DISCO_MONITORED_ARGS = {")

    -- Sort by argument number
    local sorted = {}
    for argNum, info in pairs(_DISCO_DISCOVERED) do
        table.insert(sorted, {num = argNum, info = info})
    end
    table.sort(sorted, function(a, b) return a.num < b.num.num end)

    for _, entry in ipairs(sorted) do
        local num = entry.num
        local info = entry.info
        local range = ""
        if info.minVal and info.maxVal then
            range = "  -- range: " .. string.format("%.3f", info.minVal)
                .. " to " .. string.format("%.3f", info.maxVal)
        end
        print("    [" .. num .. '] = "' .. info.label .. '",' .. range)
    end

    print("}")
    print("")
    print("[Disco] " .. #sorted .. " arguments to add")
    print("[Disco] After editing labels, send ARGS_RELOAD to port 7780 to apply")
end

-- Rename a discovered argument for the export.
-- Usage: disco_label(3011, "MASTER_ARM")
function disco_label(argNum, label)
    if _DISCO_DISCOVERED[argNum] then
        _DISCO_DISCOVERED[argNum].label = label
        print("[Disco] arg[" .. argNum .. '] labeled as "' .. label .. '"')
    else
        -- Create new entry
        _DISCO_DISCOVERED[argNum] = {
            label = label,
            lastValue = 0,
            minVal = 0,
            maxVal = 1,
            changed = false
        }
        print("[Disco] arg[" .. argNum .. '] added as "' .. label .. '"')
    end
end

-- =============================================================================
-- SECTION 5 -- Help
-- =============================================================================

function disco_help()
    print("[Disco] === Argument Discovery Commands ===")
    print("")
    print("  Scanning:")
    print("    disco_scan_baseline()      -- snapshot before flipping a switch")
    print("    disco_scan_delta()         -- show changes after flipping a switch")
    print("    disco_scan_all()           -- dump all non-zero args on device 0")
    print("    disco_scan_range(s, e)     -- scan argument range (e.g., 200-300)")
    print("    disco_scan_device(devId)   -- scan specific device by ID")
    print("    disco_scan_all_devices()   -- scan ALL devices 0-99")
    print("")
    print("  Testing clicks:")
    print("    disco_click(devId, cmdId, value)  -- test performClickableAction")
    print("    disco_setcmd(cmdId, value)        -- test LoSetCommand")
    print("")
    print("  Data dumps:")
    print("    disco_dump_selfdata()      -- dump LoGetSelfData fields")
    print("    disco_dump_all_lo()        -- dump ALL Lo* function results")
    print("")
    print("  Export:")
    print("    disco_label(argNum, name)  -- label a discovered argument")
    print("    disco_export_args()        -- output DiscoArguments.lua fragment")
    print("    disco_help()               -- show this help")
    print("")
    print("[Disco] Typical workflow:")
    print("  1. disco_scan_baseline()")
    print("  2. Flip a switch in the cockpit")
    print("  3. disco_scan_delta()")
    print("  4. disco_label(argNum, 'NAME')  -- give it a meaningful name")
    print("  5. Repeat for other switches")
    print("  6. disco_export_args()  -- get the DiscoArguments.lua fragment")
end

print("[Disco] Argument Discovery Utility v2.0 loaded. Type disco_help() for commands.")
