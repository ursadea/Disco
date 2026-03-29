--[[
    dcs_shim.lua
    Fakes all DCS globals and functions that clickabledata.lua, devices.lua,
    and command_defs.lua expect to exist. Run this BEFORE loading any DCS
    module scripts.
--]]

-- ============================================================
-- Global tables that DCS module scripts populate
-- ============================================================
devices         = {}    -- device name  -> device number
elements        = {}    -- element name -> element definition table

-- device_commands is the flat table command_defs.lua writes into.
-- We intercept writes via a metatable so we can also record which
-- device_id each command name belongs to, building a nested map:
--   device_commands_by_device[device_id][command_id] = command_name
-- This is necessary because each device has its own command ID space —
-- device 2 and device 91 both have a command_id 3001, but they are
-- completely different commands.
device_commands_by_device = {}  -- [device_id][command_id] = name

-- _current_capture_device is set by make_device_commands() below
-- so the metatable knows which device is currently being defined.
local _current_capture_device = nil

device_commands = setmetatable({}, {
    __newindex = function(t, k, v)
        rawset(t, k, v)  -- still populate the flat table as normal
        -- Also store in the per-device map if we know the current device
        if _current_capture_device ~= nil then
            local dev_id = _current_capture_device
            if not device_commands_by_device[dev_id] then
                device_commands_by_device[dev_id] = {}
            end
            -- v is the command_id (number), k is the command name (string)
            device_commands_by_device[dev_id][v] = k
        end
    end
})

-- make_device_commands(device_id) is called at the top of each device
-- block in command_defs.lua. It returns device_commands so the block
-- can write into it, but we use it to set the current capture scope.
function make_device_commands(device_id)
    _current_capture_device = device_id
    return device_commands
end

-- ============================================================
-- LockOn_Options: tells module scripts where they live on disk
-- Set by the main extractor script, not here.
-- ============================================================
LockOn_Options = LockOn_Options or {}

-- ============================================================
-- Clickable class type enum (used by define* functions)
-- ============================================================
class_type = {
    NULL   = 0,
    BTN    = 1,
    TUMB   = 2,
    SNGBTN = 3,
    LEV    = 4,
}

-- ============================================================
-- Misc DCS API stubs that some modules call at load time
-- ============================================================
function get_option_value(key)  return nil  end
function get_aircraft_type()    return ""   end
function GetSelf()              return {}   end
function mount_vfs_texture_archives() end
function mount_vfs_liveries_path()    end
function make_flyable()               end
function dofile_once()                end

-- ============================================================
-- i_18n stub — registered into package.preload so that
--   local gettext = require("i_18n")
--   _ = gettext.translate
-- works without needing an actual i_18n.lua file on disk.
-- translate() just returns the string unchanged; we don't need
-- real localisation, just something that doesn't crash.
-- ============================================================
package.preload["i_18n"] = function()
    return {
        translate  = function(s, ...) return tostring(s or "") end,
        translatef = function(s, ...) return tostring(s or "") end,
    }
end

-- Also stub common alias names other modules may use
package.preload["gettext"] = package.preload["i_18n"]
package.preload["I_18N"]   = package.preload["i_18n"]

-- ============================================================
-- Safe dofile wrapper
-- Some modules call dofile() with relative paths; we try to
-- resolve them against LockOn_Options.script_path.
-- We also keep package.path in sync so require() calls for
-- local helper modules resolve from the same directory.
-- ============================================================
local _real_dofile = dofile
function dofile(path)
    -- Update package.path to include the current script_path
    -- so any require() calls inside loaded files can find siblings
    local sp = LockOn_Options.script_path or ""
    if sp ~= "" and not package.path:find(sp:gsub("\\","\\\\"), 1, true) then
        package.path = sp .. "?.lua;" .. sp .. "?\\init.lua;" .. package.path
    end

    -- If it looks like an absolute path, use it directly
    if path:match("^%a:[/\\]") or path:match("^/") then
        local ok, err = pcall(_real_dofile, path)
        if not ok then
            -- Silently skip optional files that don't exist
        end
    else
        -- Treat as relative to script_path
        local full = sp .. path
        local ok, err = pcall(_real_dofile, full)
        if not ok then
            -- Silently skip
        end
    end
end

-- ============================================================
-- Element capture helper
-- All define* functions ultimately call this to register an
-- element. We store the raw table for later processing.
-- ============================================================
local function register_element(name, tbl)
    if name and tbl then
        elements[name] = tbl
    end
end

-- ============================================================
-- Core clickabledata element builder
-- Mirrors the structure DCS uses internally.
-- Each element has parallel arrays: class, action, arg, arg_value, arg_lim
-- ============================================================
local function make_element(hint, class, device_id, command, arg, arg_value, arg_lim)
    return {
        hint      = hint      or "",
        class     = class     or {},
        device    = device_id,
        action    = command   or {},
        arg       = arg       or {},
        arg_value = arg_value or {},
        arg_lim   = arg_lim   or {},
    }
end

-- ============================================================
-- defineToggleSwitch  (2-position toggle: 0 / 1)
-- ============================================================
function defineToggleSwitch(name, device_id, command, arg, hint)
    register_element(name, make_element(
        hint,
        { class_type.TUMB },
        device_id,
        { command },
        { arg },
        { 1 },
        { {0, 1} }
    ))
end

-- ============================================================
-- defineToggleSwitchToggled  (same as above, different arg_value)
-- ============================================================
function defineToggleSwitchToggled(name, device_id, command, arg, hint)
    defineToggleSwitch(name, device_id, command, arg, hint)
end

-- ============================================================
-- definePushButton  (momentary: press = 1, release = 0)
-- ============================================================
function definePushButton(name, device_id, command, arg, hint)
    register_element(name, make_element(
        hint,
        { class_type.BTN },
        device_id,
        { command },
        { arg },
        { 1 },
        { {0, 1} }
    ))
end

-- ============================================================
-- defineSingleCommandButton  (fires once, no release)
-- ============================================================
function defineSingleCommandButton(name, device_id, command, arg, hint)
    register_element(name, make_element(
        hint,
        { class_type.SNGBTN },
        device_id,
        { command },
        { arg },
        { 1 },
        { {0, 1} }
    ))
end

-- ============================================================
-- defineMultipositionSwitch  (rotary/multi-position)
-- count  = number of positions
-- ============================================================
function defineMultipositionSwitch(name, device_id, command, arg, count, step, hint)
    step = step or (1.0 / (count - 1))
    register_element(name, make_element(
        hint,
        { class_type.TUMB },
        device_id,
        { command },
        { arg },
        { step },
        { {0, 1} }
    ))
end

-- ============================================================
-- defineMultipositionSwitchNoBnds  (no hard limits variant)
-- ============================================================
function defineMultipositionSwitchNoBnds(name, device_id, command, arg, count, step, hint)
    defineMultipositionSwitch(name, device_id, command, arg, count, step, hint)
end

-- ============================================================
-- define3PosTumb  (3-position: -1 / 0 / +1)
-- ============================================================
function define3PosTumb(name, device_id, command, arg, hint)
    register_element(name, make_element(
        hint,
        { class_type.TUMB },
        device_id,
        { command },
        { arg },
        { 1 },
        { {-1, 1} }
    ))
end

-- ============================================================
-- defineSpringLoaded3PosTumb  (spring-loaded 3-pos)
-- ============================================================
function defineSpringLoaded3PosTumb(name, device_id, cmd_up, cmd_dn, arg, hint)
    register_element(name, make_element(
        hint,
        { class_type.TUMB, class_type.TUMB },
        device_id,
        { cmd_up, cmd_dn },
        { arg, arg },
        { 1, 1 },
        { {-1, 1}, {-1, 1} }
    ))
end

-- ============================================================
-- defineTumb  (generic tumbler/rotary with explicit limits)
-- ============================================================
function defineTumb(name, device_id, command, arg, step, limits, multireturn, gain, hint)
    local lim = limits or {0, 1}
    register_element(name, make_element(
        hint,
        { class_type.TUMB },
        device_id,
        { command },
        { arg },
        { step or 0.1 },
        { lim }
    ))
end

-- ============================================================
-- defineRotary / definePotentiometer  (analog axis/lever)
-- ============================================================
function defineRotary(name, device_id, command, arg, hint)
    register_element(name, make_element(
        hint,
        { class_type.LEV },
        device_id,
        { command },
        { arg },
        { 0 },
        { {0, 1} }
    ))
end
definePotentiometer = defineRotary  -- alias

-- ============================================================
-- defineEscortedPushButton  (push with paired release command)
-- ============================================================
function defineEscortedPushButton(name, device_id, cmd_press, cmd_rel, arg, hint)
    register_element(name, make_element(
        hint,
        { class_type.BTN, class_type.BTN },
        device_id,
        { cmd_press, cmd_rel },
        { arg, arg },
        { 1, 0 },
        { {0, 1}, {0, 1} }
    ))
end

-- ============================================================
-- defineIndicatorLight / defineIndicator  (non-clickable lights)
-- We capture them anyway — their arg number is useful for export.
-- ============================================================
function defineIndicatorLight(name, arg, hint)
    register_element(name, make_element(
        hint,
        { class_type.NULL },
        nil,
        { 0 },
        { arg },
        { 1 },
        { {0, 1} }
    ))
end
defineIndicator = defineIndicatorLight  -- alias

-- ============================================================
-- Catch-all for any other define* variants modules may use.
-- We log unrecognised calls so you can extend the shim.
-- ============================================================
local _known_defines = {
    defineToggleSwitch            = true,
    defineToggleSwitchToggled     = true,
    definePushButton              = true,
    defineSingleCommandButton     = true,
    defineMultipositionSwitch     = true,
    defineMultipositionSwitchNoBnds = true,
    define3PosTumb                = true,
    defineSpringLoaded3PosTumb    = true,
    defineTumb                    = true,
    defineRotary                  = true,
    definePotentiometer           = true,
    defineEscortedPushButton      = true,
    defineIndicatorLight          = true,
    defineIndicator               = true,
}

-- Set a metatable on _G so unknown globals produce a no-op function
-- instead of a Lua error, and we log them once.
local _logged_unknowns = {}
setmetatable(_G, {
    __index = function(t, k)
        if not _logged_unknowns[k] then
            _logged_unknowns[k] = true
            -- Uncomment the line below to debug unknown global calls:
            -- io.stderr:write("[shim] unknown global called: " .. tostring(k) .. "\n")
        end
        -- Return a no-op function so the script doesn't crash
        return function(...) end
    end
})
