--[[
    extract_f4e.lua
    ===============
    Extracts all command IDs and cockpit argument IDs from the Heatblur F-4E
    module scripts and writes them to:
        f4e_commands.json   -- full structured data for your app
        f4e_commands.csv    -- human-readable spreadsheet for reference

    REQUIREMENTS:
        - lua54.exe  (or lua51.exe / lua.exe) — single file, no install needed
          Download: https://luabinaries.sourceforge.net/  (pick Windows 64-bit)
        - dcs_shim.lua       (in same folder as this script)

    USAGE (from a command prompt in the folder containing these files):
        lua54.exe extract_f4e.lua

    CONFIGURATION:
        Edit the DCS_INSTALL_PATH below if DCS is installed somewhere else.
--]]

-- ============================================================
-- CONFIGURATION — edit this path if needed
-- ============================================================
local DCS_INSTALL_PATH = [[C:\Program Files\Eagle Dynamics\DCS World]]
local MODULE_NAME      = "F-4E"

-- ============================================================
-- Bootstrap: load the shim first
-- ============================================================
local shim_path = debug.getinfo(1, "S").source:match("^@(.+\\)") or "./"
dofile(shim_path .. "dcs_shim.lua")

-- ============================================================
-- Point LockOn_Options at the module's Cockpit\Scripts folder
-- ============================================================
local script_path = DCS_INSTALL_PATH
    .. [[\Mods\aircraft\]] .. MODULE_NAME
    .. [[\Cockpit\Scripts\]]

LockOn_Options.script_path = script_path

io.write("Loading module: " .. MODULE_NAME .. "\n")
io.write("Scripts path:   " .. script_path .. "\n\n")

-- ============================================================
-- Helper: safely load a file, return true/false + error
-- ============================================================
local function safe_load(filepath)
    local fn, err = loadfile(filepath)
    if not fn then
        return false, err
    end
    local ok, err2 = pcall(fn)
    if not ok then
        return false, err2
    end
    return true, nil
end

-- ============================================================
-- Step 1: Load devices.lua  → populates the devices{} table
-- ============================================================
local ok, err = safe_load(script_path .. "devices.lua")
if not ok then
    io.write("ERROR loading devices.lua: " .. tostring(err) .. "\n")
    os.exit(1)
end
io.write("devices.lua loaded  — " .. (function()
    local n=0; for _ in pairs(devices) do n=n+1 end; return n
end)() .. " devices found\n")

-- ============================================================
-- Step 2: Load command_defs.lua  → populates device_commands{}
-- ============================================================
ok, err = safe_load(script_path .. "command_defs.lua")
if not ok then
    io.write("WARN: command_defs.lua not loaded: " .. tostring(err) .. "\n")
    io.write("      Command names will be shown as numeric IDs.\n")
end
io.write("command_defs.lua loaded — " .. (function()
    local n=0; for _ in pairs(device_commands) do n=n+1 end; return n
end)() .. " commands found\n")

-- ============================================================
-- Step 3: Load clickabledata.lua  → populates elements{}
-- ============================================================
ok, err = safe_load(script_path .. "clickabledata.lua")
if not ok then
    io.write("ERROR loading clickabledata.lua: " .. tostring(err) .. "\n")
    os.exit(1)
end
io.write("clickabledata.lua loaded — " .. (function()
    local n=0; for _ in pairs(elements) do n=n+1 end; return n
end)() .. " elements found\n\n")

-- ============================================================
-- Build reverse-lookup tables  (id -> name)
-- ============================================================
local device_id_to_name   = {}
local command_id_to_name  = {}

for name, id in pairs(devices) do
    device_id_to_name[id] = name
end
for name, id in pairs(device_commands) do
    command_id_to_name[id] = name
end

-- ============================================================
-- Class enum to string
-- ============================================================
local class_names = { [0]="NULL", [1]="BTN", [2]="TUMB", [3]="SNGBTN", [4]="LEV" }
local function class_name(c)
    return class_names[c] or tostring(c)
end

-- ============================================================
-- Process elements into a flat list of records
-- Each record = one (element, action-slot) pair.
-- A toggle switch has 1 slot. A spring-loaded 3-pos has 2 slots.
-- ============================================================
local records = {}

for element_name, elem in pairs(elements) do
    local hint      = tostring(elem.hint or "")
    local device_id = elem.device
    local dev_name  = (device_id and device_id_to_name[device_id]) or ""

    local classes    = elem.class    or {}
    local actions    = elem.action   or {}
    local args       = elem.arg      or {}
    local arg_vals   = elem.arg_value or {}
    local arg_lims   = elem.arg_lim  or {}

    for idx = 1, #classes do
        local command_id  = actions[idx]
        local cmd_name    = (command_id and command_id_to_name[command_id]) or ""
        local arg         = args[idx]
        local arg_val     = arg_vals[idx]
        local lim         = arg_lims[idx]

        local lim_min, lim_max = "", ""
        if type(lim) == "table" then
            -- Handle nested tables (seen in some modules)
            if type(lim[1]) == "table" then lim = lim[1] end
            lim_min = tostring(lim[1] or "")
            lim_max = tostring(lim[2] or "")
        elseif type(lim) == "number" then
            lim_min = tostring(lim)
        end

        records[#records + 1] = {
            element_name = element_name,
            hint         = hint,
            device_id    = device_id or "",
            device_name  = dev_name,
            command_id   = command_id or "",
            command_name = cmd_name,
            arg          = arg or "",
            arg_value    = arg_val or "",
            lim_min      = lim_min,
            lim_max      = lim_max,
            class        = class_name(classes[idx]),
            slot         = idx,
        }
    end
end

-- Sort by device_id then command_id for predictable output
table.sort(records, function(a, b)
    if a.device_id ~= b.device_id then
        return (tonumber(a.device_id) or 0) < (tonumber(b.device_id) or 0)
    end
    return (tonumber(a.command_id) or 0) < (tonumber(b.command_id) or 0)
end)

io.write("Total action records: " .. #records .. "\n\n")

-- ============================================================
-- Write CSV output
-- ============================================================
local function escape_csv(s)
    s = tostring(s)
    if s:find('[,"\n]') then
        s = '"' .. s:gsub('"', '""') .. '"'
    end
    return s
end

local csv_path = "f4e_commands.csv"
local csv = io.open(csv_path, "w")
if not csv then
    io.write("ERROR: Could not open " .. csv_path .. " for writing.\n")
    os.exit(1)
end

csv:write(table.concat({
    "element_name","hint","device_id","device_name",
    "command_id","command_name","arg","arg_value",
    "lim_min","lim_max","class","slot"
}, ",") .. "\n")

for _, r in ipairs(records) do
    csv:write(table.concat({
        escape_csv(r.element_name),
        escape_csv(r.hint),
        escape_csv(r.device_id),
        escape_csv(r.device_name),
        escape_csv(r.command_id),
        escape_csv(r.command_name),
        escape_csv(r.arg),
        escape_csv(r.arg_value),
        escape_csv(r.lim_min),
        escape_csv(r.lim_max),
        escape_csv(r.class),
        escape_csv(r.slot),
    }, ",") .. "\n")
end
csv:close()
io.write("CSV written  -> " .. csv_path .. "\n")

-- ============================================================
-- Write JSON output
-- (Hand-rolled JSON — no external libs needed)
-- ============================================================
local function json_str(s)
    s = tostring(s)
    s = s:gsub('\\', '\\\\')
    s = s:gsub('"',  '\\"')
    s = s:gsub('\n', '\\n')
    s = s:gsub('\r', '\\r')
    s = s:gsub('\t', '\\t')
    return '"' .. s .. '"'
end

local function json_val(v)
    if type(v) == "number" then
        return tostring(v)
    elseif v == "" then
        return "null"
    else
        local n = tonumber(v)
        if n then return tostring(n) end
        return json_str(v)
    end
end

local json_path = "f4e_commands.json"
local jf = io.open(json_path, "w")
if not jf then
    io.write("ERROR: Could not open " .. json_path .. " for writing.\n")
    os.exit(1)
end

jf:write("[\n")
for i, r in ipairs(records) do
    jf:write("  {\n")
    jf:write('    "element_name": ' .. json_str(r.element_name) .. ',\n')
    jf:write('    "hint":         ' .. json_str(r.hint)         .. ',\n')
    jf:write('    "device_id":    ' .. json_val(r.device_id)    .. ',\n')
    jf:write('    "device_name":  ' .. json_str(r.device_name)  .. ',\n')
    jf:write('    "command_id":   ' .. json_val(r.command_id)   .. ',\n')
    jf:write('    "command_name": ' .. json_str(r.command_name) .. ',\n')
    jf:write('    "arg":          ' .. json_val(r.arg)          .. ',\n')
    jf:write('    "arg_value":    ' .. json_val(r.arg_value)    .. ',\n')
    jf:write('    "lim_min":      ' .. json_val(r.lim_min)      .. ',\n')
    jf:write('    "lim_max":      ' .. json_val(r.lim_max)      .. ',\n')
    jf:write('    "class":        ' .. json_str(r.class)        .. ',\n')
    jf:write('    "slot":         ' .. tostring(r.slot)         .. '\n')
    if i < #records then
        jf:write("  },\n")
    else
        jf:write("  }\n")
    end
end
jf:write("]\n")
jf:close()
io.write("JSON written -> " .. json_path .. "\n")

-- ============================================================
-- Summary by device
-- ============================================================
io.write("\n--- Command counts by device ---\n")
local by_device = {}
for _, r in ipairs(records) do
    local k = string.format("[%3s] %s", tostring(r.device_id), r.device_name)
    by_device[k] = (by_device[k] or 0) + 1
end
local keys = {}
for k in pairs(by_device) do keys[#keys+1] = k end
table.sort(keys)
for _, k in ipairs(keys) do
    io.write(string.format("  %-50s %d\n", k, by_device[k]))
end

io.write("\nDone!\n")
