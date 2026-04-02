-- =============================================================================
-- Disco Flight Assistant -- Export.lua chain-load snippet
--
-- ADD THESE LINES to your Saved Games\DCS\Scripts\Export.lua file.
-- If Export.lua does not exist yet, create it and paste these lines in.
--
-- Disco does NOT require DCS-BIOS.
-- If you use DCS-BIOS, Tacview, Helios, or any other export tool, keep
-- their existing dofile() lines intact -- DiscoExport.lua uses the standard
-- Lua export chaining pattern and will not interfere with other scripts.
-- Disco and DCS-BIOS can coexist -- they use different ports.
--
-- Transport: UDP via DCS's built-in lua-socket.dll (no extra DLLs needed)
-- Disco ports:
--   7779  DCS -> Disco.exe  (JSON telemetry, read by DiscoExportInterface)
--   7780  Disco.exe -> DCS  (commands, received by DiscoExport.lua)
-- =============================================================================

-- [BEGIN] Disco Flight Assistant
local discoOk, discoErr = pcall(function()
    local lfs = require("lfs")
    dofile(lfs.writedir() .. "Scripts\\Disco\\DiscoExport.lua")
end)
if not discoOk then
    log.write("DISCO", log.ERROR,
        "DiscoExport.lua failed to load: " .. tostring(discoErr))
end
-- [END] Disco Flight Assistant
