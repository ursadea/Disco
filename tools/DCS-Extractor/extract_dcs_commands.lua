--[[
    extract_dcs_commands.lua
    ========================
    Extracts all command IDs and cockpit argument IDs from a DCS aircraft
    module and writes them to:
        <MODULE>_commands.json   -- full structured data for your app
        <MODULE>_commands.csv    -- human-readable spreadsheet for reference

    The script searches the entire Cockpit\ folder tree recursively for
    devices.lua, command_defs.lua and clickabledata.lua — so it works with
    aircraft (like the Heatblur F-4E) that don't follow the standard
    Cockpit\Scripts\ layout.

    If multiple copies of a file are found (some modules have several), the
    script loads ALL of them so you capture every device and element defined
    across every sub-module or cockpit section.

    REQUIREMENTS:
        - lua54.exe  (or lua51.exe / lua.exe) — single file, no install needed
          Download: https://luabinaries.sourceforge.net/  (pick Windows 64-bit)
        - dcs_shim.lua       (in same folder as this script)

    USAGE (from a command prompt in the folder containing these files):
        lua54.exe extract_dcs_commands.lua

    CONFIGURATION:
        Edit DCS_INSTALL_PATH and MODULE_NAME below.
--]]

-- ============================================================
-- CONFIGURATION — edit these two lines if needed
-- ============================================================
local DCS_INSTALL_PATH = [[C:\Program Files\Eagle Dynamics\DCS World]]
local MODULE_NAME      = "F-4E"

-- ============================================================
-- Bootstrap: load the shim first
-- ============================================================
local shim_path = debug.getinfo(1, "S").source:match("^@(.+[/\\])") or "./"
dofile(shim_path .. "dcs_shim.lua")

-- Root of the cockpit folder we'll search under
local cockpit_root = DCS_INSTALL_PATH
    .. [[\Mods\aircraft\]] .. MODULE_NAME
    .. [[\Cockpit\]]

-- Set script_path to cockpit root as a sensible default; individual file
-- paths are resolved explicitly by the finder below.
LockOn_Options.script_path = cockpit_root

io.write("============================================\n")
io.write(" DCS Command ID Extractor\n")
io.write("============================================\n")
io.write("Module:       " .. MODULE_NAME  .. "\n")
io.write("Cockpit root: " .. cockpit_root .. "\n\n")

-- ============================================================
-- Helper: safely load a file, return true/false + error msg
-- ============================================================
local function safe_load(filepath)
    local fn, err = loadfile(filepath)
    if not fn then
        return false, err
    end
    local ok, err2 = pcall(fn)
    if not ok then
        return false, tostring(err2)
    end
    return true, nil
end

-- ============================================================
-- Recursive file finder using Windows 'dir' command
--
-- Searches 'root' for all files named 'filename' (exact match,
-- case-insensitive on Windows) and returns a list of full paths.
--
-- We use io.popen with 'dir /b /s' which is available on every
-- Windows installation — no extra tools needed.
-- ============================================================
local function find_files(root, filename)
    local results = {}
    -- /b = bare format (paths only), /s = recurse subdirectories
    local cmd = 'dir /b /s "' .. root .. filename .. '" 2>nul'
    local pipe = io.popen(cmd)
    if not pipe then return results end
    for line in pipe:lines() do
        local trimmed = line:match("^%s*(.-)%s*$")  -- trim whitespace
        if trimmed ~= "" then
            results[#results + 1] = trimmed
        end
    end
    pipe:close()
    return results
end

-- ============================================================
-- Find all target files under the Cockpit\ tree
-- ============================================================
io.write("Scanning Cockpit\\ folder tree...\n")

local devices_files     = find_files(cockpit_root, "devices.lua")
local commanddef_files  = find_files(cockpit_root, "command_defs.lua")
local clickable_files   = find_files(cockpit_root, "clickabledata.lua")

io.write(string.format("  Found %d × devices.lua\n",      #devices_files))
io.write(string.format("  Found %d × command_defs.lua\n", #commanddef_files))
io.write(string.format("  Found %d × clickabledata.lua\n",#clickable_files))
io.write("\n")

if #devices_files == 0 then
    io.write("ERROR: No devices.lua found under:\n  " .. cockpit_root .. "\n")
    io.write("Check that DCS_INSTALL_PATH and MODULE_NAME are correct.\n")
    os.exit(1)
end
if #clickable_files == 0 then
    io.write("ERROR: No clickabledata.lua found under:\n  " .. cockpit_root .. "\n")
    os.exit(1)
end

-- ============================================================
-- Step 1: Load ALL devices.lua files found
-- Accumulates into the global devices{} table.
-- ============================================================
io.write("--- Loading devices.lua ---\n")
for _, path in ipairs(devices_files) do
    local ok, err = safe_load(path)
    if ok then
        io.write("  OK  " .. path .. "\n")
    else
        io.write("  WARN (skipped): " .. path .. "\n       " .. tostring(err) .. "\n")
    end
end
local device_count = 0
for _ in pairs(devices) do device_count = device_count + 1 end
io.write("  → " .. device_count .. " total devices\n\n")

-- ============================================================
-- Step 2: Load ALL command_defs.lua files found (optional)
-- ============================================================
io.write("--- Loading command_defs.lua ---\n")
if #commanddef_files == 0 then
    io.write("  WARN: none found — command names will show as numeric IDs\n")
else
    for _, path in ipairs(commanddef_files) do
        local ok, err = safe_load(path)
        if ok then
            io.write("  OK  " .. path .. "\n")
        else
            io.write("  WARN (skipped): " .. path .. "\n       " .. tostring(err) .. "\n")
        end
    end
end
local cmd_count_loaded = 0
for _ in pairs(device_commands) do cmd_count_loaded = cmd_count_loaded + 1 end
io.write("  → " .. cmd_count_loaded .. " total command entries (flat)\n\n")

-- ============================================================
-- Step 3: Load ALL clickabledata.lua files found
-- Each one adds to the global elements{} table.
-- ============================================================
io.write("--- Loading clickabledata.lua ---\n")
for _, path in ipairs(clickable_files) do
    -- Point script_path to the directory of the file being loaded
    -- so any relative dofile() calls inside it resolve correctly.
    LockOn_Options.script_path = path:match("^(.+[/\\])") or cockpit_root
    local ok, err = safe_load(path)
    if ok then
        io.write("  OK  " .. path .. "\n")
    else
        io.write("  WARN (skipped): " .. path .. "\n       " .. tostring(err) .. "\n")
    end
end
local elem_count = 0
for _ in pairs(elements) do elem_count = elem_count + 1 end
io.write("  → " .. elem_count .. " total elements\n\n")

-- ============================================================
-- Build reverse-lookup tables  (id -> name)
-- ============================================================

-- device_id -> device_name
local device_id_to_name = {}
for name, id in pairs(devices) do
    device_id_to_name[id] = name
end

-- command name lookup: device_commands_by_device[device_id][command_id] -> name
-- Already built in the shim via the metatable intercept on device_commands.
-- We just reference it directly below when building records.

-- Count total named commands across all devices for the status line
local cmd_count = 0
for _, cmds in pairs(device_commands_by_device) do
    for _ in pairs(cmds) do cmd_count = cmd_count + 1 end
end
io.write("Per-device command name entries: " .. cmd_count .. "\n\n")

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
        -- Look up the command name scoped to this specific device,
        -- not from the global flat table (which has collisions across devices)
        local dev_cmds    = device_commands_by_device[device_id] or {}
        local cmd_name    = (command_id and dev_cmds[command_id]) or ""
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

local csv_path = MODULE_NAME:lower() .. "_commands.csv"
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
    elseif v == nil or v == "" then
        return "null"
    else
        local n = tonumber(v)
        if n then return tostring(n) end
        return json_str(v)
    end
end

local json_path = MODULE_NAME:lower() .. "_commands.json"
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

-- ============================================================
-- Disco-specific output: consolidated controls
-- Groups multi-slot elements into single records with on/off commands
-- and maps arg IDs for state monitoring.
-- ============================================================

-- Group records by element_name
local grouped = {}
for _, r in ipairs(records) do
    local key = r.element_name
    if not grouped[key] then
        grouped[key] = {
            element_name = r.element_name,
            hint         = r.hint,
            device_id    = r.device_id,
            device_name  = r.device_name,
            slots        = {},
            arg          = nil,  -- first non-null arg we see
            class        = r.class,
        }
    end
    local g = grouped[key]
    g.slots[#g.slots + 1] = {
        command_id   = r.command_id,
        command_name = r.command_name,
        arg_value    = r.arg_value,
        class        = r.class,
        slot         = r.slot,
    }
    -- Capture the first non-null arg for state monitoring
    if g.arg == nil and r.arg ~= nil and r.arg ~= "" then
        g.arg = r.arg
    end
end

-- Build Disco controls: one entry per element
local disco_controls = {}
for _, g in pairs(grouped) do
    local ctrl = {
        name         = g.element_name,
        hint         = g.hint,
        device_id    = g.device_id,
        device_name  = g.device_name,
        arg          = g.arg,
        class        = g.class,
        command_on   = nil,   -- slot 1 command (activate)
        command_off  = nil,   -- slot 2 command (deactivate)
        value_on     = nil,   -- slot 1 arg_value
        value_off    = nil,   -- slot 2 arg_value
        extra_slots  = {},    -- any slots beyond 2
    }

    for _, s in ipairs(g.slots) do
        if s.slot == 1 then
            ctrl.command_on = s.command_id
            ctrl.value_on   = s.arg_value
        elseif s.slot == 2 then
            ctrl.command_off = s.command_id
            ctrl.value_off   = s.arg_value
        else
            ctrl.extra_slots[#ctrl.extra_slots + 1] = {
                command = s.command_id,
                value   = s.arg_value,
            }
        end
    end

    disco_controls[#disco_controls + 1] = ctrl
end

-- Sort by device_id then command_on
table.sort(disco_controls, function(a, b)
    if a.device_id ~= b.device_id then
        return (tonumber(a.device_id) or 0) < (tonumber(b.device_id) or 0)
    end
    return (tonumber(a.command_on) or 0) < (tonumber(b.command_on) or 0)
end)

-- Write Disco JSON
local disco_path = MODULE_NAME:lower() .. "_disco_controls.json"
local df = io.open(disco_path, "w")
if not df then
    io.write("ERROR: Could not open " .. disco_path .. " for writing.\n")
else
    df:write("[\n")
    for i, c in ipairs(disco_controls) do
        df:write("  {\n")
        df:write('    "name":       ' .. json_str(tostring(c.name)) .. ',\n')
        df:write('    "hint":       ' .. json_str(tostring(c.hint)) .. ',\n')
        df:write('    "device_id":  ' .. json_val(c.device_id) .. ',\n')
        df:write('    "device_name":' .. json_str(tostring(c.device_name)) .. ',\n')
        df:write('    "arg":        ' .. json_val(c.arg) .. ',\n')
        df:write('    "class":      ' .. json_str(tostring(c.class)) .. ',\n')
        df:write('    "command_on": ' .. json_val(c.command_on) .. ',\n')
        df:write('    "command_off":' .. json_val(c.command_off) .. ',\n')
        df:write('    "value_on":   ' .. json_val(c.value_on) .. ',\n')
        df:write('    "value_off":  ' .. json_val(c.value_off) .. '\n')

        if #c.extra_slots > 0 then
            df:write('    "extra_slots": [\n')
            for j, es in ipairs(c.extra_slots) do
                df:write('      {"command": ' .. json_val(es.command) .. ', "value": ' .. json_val(es.value) .. '}')
                if j < #c.extra_slots then df:write(',') end
                df:write('\n')
            end
            df:write('    ]\n')
        end

        if i < #disco_controls then
            df:write("  },\n")
        else
            df:write("  }\n")
        end
    end
    df:write("]\n")
    df:close()
    io.write("Disco JSON written -> " .. disco_path .. "\n")
end
