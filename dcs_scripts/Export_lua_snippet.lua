-- =============================================================================
-- Disco Flight Assistant -- Export.lua chain-load snippet
--
-- ADD THESE LINES to your Saved Games\DCS\Scripts\Export.lua file.
-- If Export.lua does not exist yet, create it and paste these lines in.
--
-- Disco does NOT require DCS-BIOS.
-- If you use other DCS-BIOS dependent software (Helios, StreamDeck, etc.)
-- you may keep your existing DCS-BIOS dofile() lines alongside this snippet.
-- Disco and DCS-BIOS can coexist in Export.lua -- they use different ports.
--
-- Disco ports:
--   7779  DCS -> Disco.exe  (JSON telemetry, read by DiscoExportInterface)
--   7780  Disco.exe -> DCS  (CLICK commands, received by DiscoExport.lua)
-- =============================================================================

-- DISCO FLIGHT ASSISTANT -- BEGIN
local discoOk, discoErr = pcall(function()
    local lfs = require("lfs")
    dofile(lfs.writedir() .. "Scripts\\Disco\\DiscoExport.lua")
end)
if not discoOk then
    log.write("DISCO", log.ERROR,
        "DiscoExport.lua failed to load: " .. tostring(discoErr))
end
-- DISCO FLIGHT ASSISTANT -- END
