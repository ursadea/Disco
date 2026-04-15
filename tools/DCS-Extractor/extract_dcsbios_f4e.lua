--[[
    extract_dcsbios_f4e.lua
    =======================
    Extracts all control definitions from the DCS-BIOS F-4E.lua module and
    writes the full structured output to:
        ../../disco-io/data/F-4E.json

    This replaces the older extract_f4e.lua approach (which only parsed
    clickabledata.lua and had no sensor/telemetry outputs).

    The extractor shims the DCS-BIOS Module class so that every define*
    call is intercepted and recorded without needing DCS to be running.

    USAGE (from this folder):
        lua55.exe extract_dcsbios_f4e.lua

    CONFIGURATION:
        Edit DCSBIOS_PATH below if your DCS-BIOS installation is elsewhere.
--]]

-- ============================================================
-- CONFIGURATION
-- ============================================================
local DCSBIOS_PATH = [[C:\Users\conbe\DCS Mods\DCS-BIOS_v0.11.3\DCS-BIOS]]
local F4E_LUA = DCSBIOS_PATH .. [[\lib\modules\aircraft_modules\F-4E.lua]]

-- Output path relative to this script's directory
local script_dir = (debug.getinfo(1, "S").source:match("^@(.+[/\\])") or "./")
local OUTPUT_PATH = script_dir .. [[..\..\disco-io\data\F-4E.json]]

-- ============================================================
-- Captured data
-- ============================================================
local inputs  = {}
local outputs = {}

-- Track IDs to avoid duplicates (DCS-BIOS can call helpers that
-- delegate to base methods, which would double-register)
local seen_ids = {}

local function add_input(id, typ, device_id, command_id, command_id_2, arg_number, category, description)
    if seen_ids[id] then return end
    seen_ids[id] = true
    inputs[#inputs + 1] = {
        id          = id,
        type        = typ,
        device_id   = device_id,
        command_id  = command_id,
        command_id_2 = command_id_2,  -- nil for most controls
        arg_number  = arg_number,
        category    = tostring(category or ""),
        description = tostring(description or ""),
    }
end

local function add_output(id, typ, arg_number, range, max_value, max_length, category, description)
    if seen_ids[id] then return end
    seen_ids[id] = true
    outputs[#outputs + 1] = {
        id          = id,
        type        = typ,
        arg_number  = arg_number,
        range       = range,
        max_value   = max_value,
        max_length  = max_length,
        category    = tostring(category or ""),
        description = tostring(description or ""),
    }
end

-- ============================================================
-- Fake dev0 for executing getter closures
-- Calls get_argument_value(n) with n recorded; returns 0.5.
-- ============================================================
local function make_fake_dev0()
    local recorded = {}
    local dev0 = setmetatable({}, {
        __index = function(_, k)
            if k == "get_argument_value" then
                return function(self_dev, n)
                    recorded[#recorded + 1] = n
                    return 0.5
                end
            end
            -- any other method called on dev0 → no-op returning 0
            return function(...) return 0 end
        end
    })
    return dev0, recorded
end

-- ============================================================
-- Module shim
-- Mirrors the DCS-BIOS Module class interface just enough to
-- capture every define* call made in F-4E.lua.
-- ============================================================
local Module = {}
Module.__index = Module

-- Module.round / Module.round2 / Module.parse_indication / Module.cap
-- are used inside getter closures in F-4E.lua
function Module.round(n)
    return math.floor((tonumber(n) or 0) + 0.5)
end
function Module.round2(n, dp)
    return tonumber(n) or 0
end
function Module.parse_indication(indicator_id)
    -- Returns an empty table; getters that use this will silently return nil
    return {}
end
function Module.parse_cockpit_params()
    return {}
end
function Module.cap(v, min_v, max_v, cycle)
    return tonumber(v) or 0
end

-- Module:new — creates a new Module instance (the F_4E object)
function Module:new(name, baseAddress, acftList)
    local inst = setmetatable({}, self)
    self.__index = self
    return inst
end

-- ============================================================
-- INPUT controls
-- ============================================================

function Module:definePushButton(id, device_id, command, arg_number, category, description)
    add_input(id, "push_button", device_id, command, nil, arg_number, category, description)
end

function Module:defineInputOnlyPushButton(id, device_id, command, category, description)
    add_input(id, "push_button", device_id, command, nil, nil, category, description)
end

function Module:defineInputOnlyPushButtonNoOff(id, device_id, command, category, description)
    add_input(id, "push_button", device_id, command, nil, nil, category, description)
end

function Module:defineInputOnlyPushButtonWithValues(id, device_id, command, on_press, on_release, category, description)
    add_input(id, "push_button", device_id, command, nil, nil, category, description)
end

function Module:defineInputOnlySetStatePushButton(id, device_id, command, category, description)
    add_input(id, "push_button", device_id, command, nil, nil, category, description)
end

function Module:defineToggleSwitch(id, device_id, command, arg_number, category, description)
    add_input(id, "toggle_switch", device_id, command, nil, arg_number, category, description)
end

function Module:defineToggleSwitchManualRange(id, device_id, command, arg_number, limits, category, description)
    add_input(id, "toggle_switch", device_id, command, nil, arg_number, category, description)
end

function Module:defineToggleSwitchToggleOnly(id, device_id, command, arg_number, category, description)
    add_input(id, "toggle_switch", device_id, command, nil, arg_number, category, description)
end

function Module:definePotentiometer(id, device_id, command, arg_number, limits, category, description)
    add_input(id, "potentiometer", device_id, command, nil, arg_number, category, description)
end

function Module:defineRotary(id, device_id, command, arg_number, category, description)
    add_input(id, "rotary", device_id, command, nil, arg_number, category, description)
end

function Module:define3PosTumb(id, device_id, command, arg_number, category, description)
    add_input(id, "3pos_switch", device_id, command, nil, arg_number, category, description)
end

function Module:defineTumb(id, device_id, command, arg_number, step, limits, output_map, cycle, category, description)
    add_input(id, "tumb", device_id, command, nil, arg_number, category, description)
end

function Module:defineMultipositionSwitch(id, device_id, command, arg_number, num_positions, increment, category, description)
    add_input(id, "multiposition_switch", device_id, command, nil, arg_number, category, description)
end

function Module:defineMultipositionSwitchWithCycle(id, device_id, command, arg_number, num_positions, increment, cycle, category, description)
    add_input(id, "multiposition_switch", device_id, command, nil, arg_number, category, description)
end

-- Spring-loaded 3-pos: down_switch and up_switch may differ
function Module:defineSpringloaded_3PosTumb(id, device_id, down_switch, up_switch, arg_number, category, description)
    local cmd2 = (up_switch ~= down_switch) and up_switch or nil
    add_input(id, "spring_3pos", device_id, down_switch, cmd2, arg_number, category, description)
end

function Module:defineSpringloaded_3PosTumbWithRange(id, device_id, down_switch, up_switch, arg_number, range, category, description)
    local cmd2 = (up_switch ~= down_switch) and up_switch or nil
    add_input(id, "spring_3pos", device_id, down_switch, cmd2, arg_number, category, description)
end

function Module:defineRockerSwitch(id, device_id, pos_cmd, pos_stop_cmd, neg_cmd, neg_stop_cmd, arg_number, category, description)
    add_input(id, "rocker_switch", device_id, pos_cmd, neg_cmd, arg_number, category, description)
end

function Module:defineSetCommandTumb(id, device_id, command, arg_number, step, limits, output_map, cycle, category, description)
    add_input(id, "tumb", device_id, command, nil, arg_number, category, description)
end

function Module:defineVariableStepTumb(id, device_id, command, arg_number, step_multiplier, category, description)
    add_input(id, "variable_step_tumb", device_id, command, nil, arg_number, category, description)
end

function Module:defineFixedStepTumb(id, device_id, command, arg_number, step, limits, rel_args, output_map, category, description)
    add_input(id, "fixed_step_tumb", device_id, command, nil, arg_number, category, description)
end

function Module:defineFixedStepInput(id, device_id, command, rel_args, category, description)
    add_input(id, "fixed_step_input", device_id, command, nil, nil, category, description)
end

function Module:defineEjectionHandleSwitch(id, device_id, command, arg_number, category, description)
    add_input(id, "ejection_handle", device_id, command, nil, arg_number, category, description)
end

function Module:defineReadWriteRadio(id, device_id, max_length, decimal_places, scale_factor, description)
    add_input(id, "radio", device_id, nil, nil, nil, nil, description)
end

function Module:defineLoSetCommand(id, iCommand, category, description)
    add_input(id, "lo_set_command", nil, iCommand, nil, nil, category, description)
end

function Module:defineLoSetCommand2Pos(id, iCommand_off, iCommand_on, category, description)
    add_input(id, "lo_set_command_2pos", nil, iCommand_on, iCommand_off, nil, category, description)
end

function Module:defineLoSetCommand2PosToggle(id, iCommand_off, iCommand_on, arg_number, category, description)
    add_input(id, "lo_set_command_2pos", nil, iCommand_on, iCommand_off, arg_number, category, description)
end

-- ============================================================
-- OUTPUT controls
-- ============================================================

function Module:defineFloat(id, arg_number, limits, category, description)
    local range = nil
    if type(limits) == "table" then
        range = { limits[1], limits[2] }
    end
    add_output(id, "float", arg_number, range, nil, nil, category, description)
end

function Module:define8BitFloat(id, arg_number, limits, category, description)
    self:defineFloat(id, arg_number, limits, category, description)
end

function Module:defineFloatValue(id, arg_number, max_value, limits, category, description)
    local range = type(limits) == "table" and { limits[1], limits[2] } or nil
    add_output(id, "float", arg_number, range, max_value, nil, category, description)
end

function Module:defineGaugeValue(id, arg_number, output_range, category, description)
    local range = type(output_range) == "table" and { output_range[1], output_range[2] } or nil
    add_output(id, "float", arg_number, range, nil, nil, category, description)
end

function Module:defineIndicatorLight(id, arg_number, category, description)
    add_output(id, "indicator_light", arg_number, {0, 1}, nil, nil, category, description)
end

function Module:defineIndicatorLightInverted(id, arg_number, category, description)
    add_output(id, "indicator_light", arg_number, {0, 1}, nil, nil, category, description)
end

function Module:defineGatedIndicatorLight(id, arg_number, min_val, max_val, category, description)
    add_output(id, "indicator_light", arg_number, {min_val, max_val}, nil, nil, category, description)
end

function Module:defineFloatFromDrawArgument(id, arg_number, category, description)
    add_output(id, "float", arg_number, {0, 1}, nil, nil, category, description)
end

function Module:defineFullRangeFloatFromExternalDrawArgument(id, arg_number, category, description)
    add_output(id, "float", arg_number, {-1, 1}, nil, nil, category, description)
end

function Module:defineFloatFromExternalDrawArgument(id, arg_number, limits, category, description)
    local range = type(limits) == "table" and { limits[1], limits[2] } or nil
    add_output(id, "float", arg_number, range, nil, nil, category, description)
end

function Module:defineBitFromDrawArgument(id, draw_arg_id, category, description)
    add_output(id, "bit", draw_arg_id, {0, 1}, nil, nil, category, description)
end

-- defineIntegerFromGetter: call the getter with a fake dev0 to discover arg_number
function Module:defineIntegerFromGetter(id, getter, maxValue, category, description)
    local dev0, recorded = make_fake_dev0()
    pcall(getter, dev0)
    local arg_num = recorded[1]   -- first get_argument_value call → primary arg
    add_output(id, "integer", arg_num, {0, maxValue}, maxValue, nil, category, description)
end

-- define8BitFloatFromGetter
function Module:define8BitFloatFromGetter(id, getter, limits, category, description)
    local dev0, recorded = make_fake_dev0()
    pcall(getter, dev0)
    local arg_num = recorded[1]
    local range = type(limits) == "table" and { limits[1], limits[2] } or nil
    add_output(id, "float", arg_num, range, nil, nil, category, description)
end

-- defineString: call getter with fake dev0 to discover any arg_numbers used
function Module:defineString(id, getter, max_length, category, description)
    local dev0, recorded = make_fake_dev0()
    pcall(getter, dev0)
    local arg_num = recorded[1]   -- nil if getter doesn't call get_argument_value
    add_output(id, "string", arg_num, nil, nil, max_length, category, description)
end

-- ============================================================
-- No-op stubs for bookkeeping/allocation methods
-- ============================================================
function Module:addControl() end
function Module:addExportHook() end
function Module:addInputProcessor() end
function Module:addFixedStepInputProcessor() end
function Module:addTwoCommandFixedStepInputProcessor() end
function Module:reserveIntValue() return 0 end
function Module:reserveStringValue() return "" end
function Module:allocateString() end
function Module:allocateInt() end
function Module:addressDefineIdentifier() end
function Module:defineReadOnlyRadio() end
function Module:defineRadio() end
function Module:defineRadioWheel() end
function Module:defineSeatPosition() end

-- ============================================================
-- Register Module in package.preload BEFORE loading F-4E.lua
-- ============================================================
package.preload["Scripts.DCS-BIOS.lib.modules.Module"] = function()
    return Module
end

-- ============================================================
-- Stub: module("F-4E", package.seeall) — Lua 5.1 idiom, no-op here
-- ============================================================
module = function(...) end  -- luacheck: ignore

-- ============================================================
-- Catch-all on _G: unknown globals → no-op function (prevents crashes)
-- ============================================================
setmetatable(_G, {
    __index = function(t, k)
        return function(...) return nil end
    end
})

-- ============================================================
-- Load F-4E.lua
-- ============================================================
io.write("Loading F-4E.lua from DCS-BIOS...\n")
io.write("  " .. F4E_LUA .. "\n\n")

local fn, err = loadfile(F4E_LUA)
if not fn then
    io.write("ERROR: Could not load F-4E.lua: " .. tostring(err) .. "\n")
    os.exit(1)
end

local ok, run_err = pcall(fn)
if not ok then
    io.write("ERROR: F-4E.lua execution failed: " .. tostring(run_err) .. "\n")
    os.exit(1)
end

io.write(string.format("Captured: %d inputs, %d outputs\n\n", #inputs, #outputs))

-- ============================================================
-- JSON serialisation (hand-rolled — no external libs)
-- ============================================================
local function json_escape(s)
    s = tostring(s)
    s = s:gsub('\\', '\\\\')
    s = s:gsub('"',  '\\"')
    s = s:gsub('\n', '\\n')
    s = s:gsub('\r', '\\r')
    s = s:gsub('\t', '\\t')
    return s
end

local function jstr(s)
    if s == nil then return "null" end
    return '"' .. json_escape(s) .. '"'
end

local function jnum(n)
    if n == nil then return "null" end
    local t = tonumber(n)
    if t == nil then return "null" end
    -- emit as integer if it has no fractional part
    if t == math.floor(t) then
        return string.format("%d", t)
    end
    return tostring(t)
end

local function jrange(r)
    if r == nil then return "null" end
    return string.format("[%s, %s]", jnum(r[1]), jnum(r[2]))
end

-- ============================================================
-- Sort helpers
-- ============================================================
table.sort(inputs, function(a, b)
    if (a.device_id or 0) ~= (b.device_id or 0) then
        return (a.device_id or 0) < (b.device_id or 0)
    end
    if (a.command_id or 0) ~= (b.command_id or 0) then
        return (a.command_id or 0) < (b.command_id or 0)
    end
    return (a.id or "") < (b.id or "")
end)

table.sort(outputs, function(a, b)
    if (a.arg_number or 0) ~= (b.arg_number or 0) then
        return (a.arg_number or 0) < (b.arg_number or 0)
    end
    return (a.id or "") < (b.id or "")
end)

-- ============================================================
-- Write JSON
-- ============================================================
local jf = io.open(OUTPUT_PATH, "w")
if not jf then
    io.write("ERROR: Cannot open output file: " .. OUTPUT_PATH .. "\n")
    os.exit(1)
end

jf:write('{\n')
jf:write('  "aircraft": "F-4E-45MC",\n')

-- inputs array
jf:write('  "inputs": [\n')
for i, r in ipairs(inputs) do
    jf:write('    {\n')
    jf:write('      "id":           ' .. jstr(r.id)          .. ',\n')
    jf:write('      "type":         ' .. jstr(r.type)        .. ',\n')
    jf:write('      "device_id":    ' .. jnum(r.device_id)   .. ',\n')
    jf:write('      "command_id":   ' .. jnum(r.command_id)  .. ',\n')
    if r.command_id_2 then
        jf:write('      "command_id_2": ' .. jnum(r.command_id_2) .. ',\n')
    end
    jf:write('      "arg_number":   ' .. jnum(r.arg_number)  .. ',\n')
    jf:write('      "category":     ' .. jstr(r.category)    .. ',\n')
    jf:write('      "description":  ' .. jstr(r.description) .. '\n')
    if i < #inputs then
        jf:write('    },\n')
    else
        jf:write('    }\n')
    end
end
jf:write('  ],\n')

-- outputs array
jf:write('  "outputs": [\n')
for i, r in ipairs(outputs) do
    jf:write('    {\n')
    jf:write('      "id":          ' .. jstr(r.id)         .. ',\n')
    jf:write('      "type":        ' .. jstr(r.type)       .. ',\n')
    jf:write('      "arg_number":  ' .. jnum(r.arg_number) .. ',\n')
    if r.range then
        jf:write('      "range":       ' .. jrange(r.range)   .. ',\n')
    end
    if r.max_value then
        jf:write('      "max_value":   ' .. jnum(r.max_value)  .. ',\n')
    end
    if r.max_length then
        jf:write('      "max_length":  ' .. jnum(r.max_length) .. ',\n')
    end
    jf:write('      "category":    ' .. jstr(r.category)   .. ',\n')
    jf:write('      "description": ' .. jstr(r.description) .. '\n')
    if i < #outputs then
        jf:write('    },\n')
    else
        jf:write('    }\n')
    end
end
jf:write('  ]\n')

jf:write('}\n')
jf:close()

io.write("Output written -> " .. OUTPUT_PATH .. "\n")

-- ============================================================
-- Summary
-- ============================================================
io.write("\n--- Input types ---\n")
local type_counts = {}
for _, r in ipairs(inputs) do
    type_counts[r.type] = (type_counts[r.type] or 0) + 1
end
local tkeys = {}
for k in pairs(type_counts) do tkeys[#tkeys+1] = k end
table.sort(tkeys)
for _, k in ipairs(tkeys) do
    io.write(string.format("  %-30s %d\n", k, type_counts[k]))
end

io.write("\n--- Output types ---\n")
local otype_counts = {}
for _, r in ipairs(outputs) do
    otype_counts[r.type] = (otype_counts[r.type] or 0) + 1
end
local otkeys = {}
for k in pairs(otype_counts) do otkeys[#otkeys+1] = k end
table.sort(otkeys)
for _, k in ipairs(otkeys) do
    io.write(string.format("  %-30s %d\n", k, otype_counts[k]))
end

io.write("\nDone!\n")
