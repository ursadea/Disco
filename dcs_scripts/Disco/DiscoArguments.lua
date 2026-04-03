-- =============================================================================
-- Disco Flight Assistant -- Argument Monitoring Table
-- Version: 1.0
-- Deploy to: Saved Games\DCS\Scripts\Disco\DiscoArguments.lua
--
-- This file defines which DCS cockpit argument numbers to monitor.
-- When a monitored argument's value changes by more than 0.005, it is
-- included in the next JSON packet sent to Disco.exe under the "args" key.
--
-- HOW TO FIND ARGUMENT NUMBERS (Witchcraft method):
-- =================================================
-- 1. Load DCS with the F-4E in a mission.
-- 2. Open the DCS Lua console (Witchcraft or the in-game F10 console).
-- 3. Run this snapshot command to see all non-zero args RIGHT NOW:
--
--    for i=0,999 do
--      local v = GetDevice(0):get_argument_value(i)
--      if v and math.abs(v) > 0.001 then
--        log.write("DISCO_ARG", log.INFO, "arg["..i.."] = "..string.format("%.4f",v))
--      end
--    end
--
-- 4. Trigger the cockpit state change (flip the switch, press the button).
-- 5. Run the snapshot again and compare.  The argument that changed is what
--    you need.  Add it to this table with a descriptive name.
--
-- Alternatively, send "DEBUG_DUMP\n" to Disco's inbound port (7780) while
-- DCS is running -- DiscoExport.lua will log all non-zero args automatically.
--
-- HOT-RELOAD (no DCS restart required):
-- ======================================
-- After editing this file, send "ARGS_RELOAD\n" to port 7780 from Disco.exe.
-- DiscoExport.lua will re-execute this file and begin monitoring new args.
--
-- TABLE FORMAT:
-- DISCO_MONITORED_ARGS[argNum] = "friendly_name"
--   argNum       : integer, the argument number for GetDevice(0):get_argument_value()
--   friendly_name: string label used in dcs.log and the Disco event system
--
-- DEVICE NOTE:
-- All entries below use GetDevice(0), which holds the main panel visual state.
-- If Witchcraft discovery shows an indicator on a different device, note it
-- in a comment here and update DiscoExport.lua to query that device separately.
-- =============================================================================

DISCO_MONITORED_ARGS = {

    -- =========================================================================
    -- F-4E GEAR & HOOK  (device 20: GEARANDHOOK)
    -- =========================================================================
    -- Arg numbers confirmed against tools/DCS-Extractor/f-4e_disco_controls.json

    [5]   = "gear_handle",     -- PNT_GEARHANDLE_PILOT  — 0.0=UP, 1.0=DOWN
    [974] = "hook_handle",     -- PNT_HOOK_HANDLE       — 0.0=UP, 1.0=DOWN

    -- =========================================================================
    -- F-4E CONTROL SURFACES  (device 25: CONTROLSURFACES)
    -- =========================================================================

    [222]  = "flap_handle",    -- PNT_PILOT_SLATS_SWITCH — 0.0=UP, 0.5=HALF, 1.0=FULL
                               -- NOTE: F-4E uses slats, not dedicated flap handle.
                               -- This arg tracks the slats/flap switch position.

    [2610] = "speedbrake",     -- throttle_R_mic_switch_help (speed brake)
                               -- 0.0=IN, 1.0=OUT

    -- =========================================================================
    -- F-4E WEAPON SYSTEM  (device 27: WEAPONS)
    -- =========================================================================

    [247] = "master_arm",      -- PNT_MASTER_ARM — 0.0=SAFE, 1.0=ARMED

    -- =========================================================================
    -- F-4E RWR INTERFACE  (device 67: RWR_INTERFACE)
    -- =========================================================================
    -- IMPORTANT: These are BUTTON INPUT args (class: "BTN"), not indicator lights.
    -- They detect when the pilot *presses* a panel button, not when an RWR
    -- display light illuminates.  For RWR light-based callouts (e.g. "Missile
    -- launch!"), the actual indicator arg numbers must be discovered separately
    -- via Witchcraft or DEBUG_DUMP and added to this table.
    --
    -- Arg numbers confirmed against tools/DCS-Extractor/f-4e_disco_controls.json

    [390] = "rwr_power",       -- PNT_APR_SYSTEM_POWER_BUTTON
    [383] = "rwr_handoff",     -- PNT_APR_E_SAM_BUTTON
    [384] = "rwr_launch",      -- PNT_APR_MISSILE_LAUNCH_BUTTON
    [381] = "rwr_priority",    -- PNT_APR_I_SAM_BUTTON
    [382] = "rwr_search",      -- PNT_APR_G_SAM_BUTTON
    [385] = "rwr_low_alt",     -- PNT_APR_AAA_DEF_BUTTON
    [386] = "rwr_tgt_sep",     -- PNT_APR_AI_BUTTON
    [388] = "rwr_unknown",     -- PNT_APR_AAA_CGI_BUTTON
    [387] = "rwr_sys_test",    -- PNT_APR_G_LORO_BUTTON

    -- =========================================================================
    -- TODO: RWR INDICATOR LIGHTS
    -- =========================================================================
    -- The entries above monitor button presses only.  To detect illuminated
    -- RWR lights (missile launch, SAM activity, etc.), find the indicator arg
    -- numbers via Witchcraft or DEBUG_DUMP and add them here.
    -- Example procedure:
    --   1. Load F-4E in a mission with RWR powered on.
    --   2. Send DEBUG_DUMP\n to 127.0.0.1:7780.
    --   3. Fly into a SAM engagement zone and send DEBUG_DUMP again.
    --   4. Compare outputs — the arg that changed is the indicator light arg.
    --   5. Add it here and send ARGS_RELOAD\n to hot-reload without restarting DCS.

}
