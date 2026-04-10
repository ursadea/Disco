-- [BEGIN] Disco-IO Shim
-- Add this snippet to Saved Games\DCS\Scripts\Export.lua
-- AFTER the DiscoExport.lua snippet (from Export_lua_snippet.lua).
-- The shim uses the hook-chaining pattern so it coexists safely with
-- DiscoExport.lua, DCS-BIOS, Tacview, Helios, etc.
local discoIOOk, discoIOErr = pcall(function()
    local lfs = require("lfs")
    dofile(lfs.writedir() .. "Scripts\\DiscoIO\\DiscoIOShim.lua")
end)
if not discoIOOk then
    log.write("DISCO-IO", log.ERROR,
        "DiscoIOShim.lua failed to load: " .. tostring(discoIOErr))
end
-- [END] Disco-IO Shim
