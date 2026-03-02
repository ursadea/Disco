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
    -- F-4E ALR-46 RWR INDICATOR LIGHTS
    -- =========================================================================
    -- ALL VALUES BELOW ARE PLACEHOLDERS (999).
    -- Replace with real argument numbers found via Witchcraft.
    -- See Witchcraft procedure above, or trigger DEBUG_DUMP.
    --
    -- Test procedure for each light:
    --   1. Fly into a SAM engagement zone with the correct condition.
    --   2. Observe which arg changes in the DEBUG_DUMP output.
    --   3. Replace the 999 with that number.

    -- NOTE: Lua tables cannot have duplicate keys. Until real arg numbers
    -- are discovered, each placeholder is commented out after the first
    -- to avoid overwriting each other. Uncomment and set real values.

    -- [???] = "rwr_launch",     -- MISSILE LAUNCH light
    --                           -- Test: Enter SAM engagement envelope.
    --                           -- Expected: 0.0 -> 1.0 when lit.

    -- [???] = "rwr_activity",   -- ACTIVITY / SAM guidance received
    --                           -- Test: SAM locks on, not yet launched.

    -- [???] = "rwr_handoff",    -- HANDOFF mode indicator light
    --                           -- Test: Press HANDOFF button on RWR panel.

    -- [???] = "rwr_unknown",    -- UNKNOWN emitter indicator
    --                           -- Test: Unknown radar type detected.

    -- [???] = "rwr_power",      -- RWR system power state
    --                           -- Test: Toggle RWR power switch.
    --                           -- Expected: 0.0 (off) <-> 1.0 (on)

    -- [???] = "rwr_search",     -- SEARCH mode active
    -- [???] = "rwr_priority",   -- PRIORITY mode (vs OPEN)
    -- [???] = "rwr_open",       -- OPEN mode (default; 1.0 at startup)
    -- [???] = "rwr_low_alt",    -- LOW ALT mode

    -- =========================================================================
    -- F-4E FLIGHT CONTROLS (for WSO callouts -- Phase 5+)
    -- =========================================================================

    -- [???] = "gear_handle",    -- Landing gear handle
    --                           -- 0.0 = UP, 1.0 = DOWN
    --                           -- Test: Lower and raise gear.

    -- [???] = "flap_handle",    -- Flap handle position
    --                           -- 0.0 = UP, 0.5 = HALF, 1.0 = FULL

    -- [???] = "speedbrake",     -- Speed brake position
    --                           -- Test: Extend speed brake.

    -- =========================================================================
    -- F-4E WEAPON SYSTEM
    -- =========================================================================

    -- [???] = "master_arm",     -- Master Arm switch state
    --                           -- 0.0 = SAFE, 1.0 = ARMED

    -- =========================================================================
    -- INSTRUCTIONS FOR FIRST WITCHCRAFT SESSION
    -- =========================================================================
    -- STEP 1: Load F-4E in any DCS mission with the RWR powered on.
    -- STEP 2: From Disco.exe (or a UDP send utility), send:
    --           DEBUG_DUMP\n   ->  127.0.0.1 : 7780
    -- STEP 3: Open Saved Games\DCS\Logs\dcs.log and search for "DISCO".
    --         Find "--- Device 0 non-zero arguments ---" section.
    -- STEP 4: Note all non-zero arg numbers. These are the cockpit's
    --         current state. Args near 1.0 are likely panel lights or
    --         switches that are ON.
    -- STEP 5: Trigger a cockpit change (e.g. lower landing gear).
    --         Send DEBUG_DUMP again.
    -- STEP 6: Compare the two dumps. The arg that changed from 0.0 to 1.0
    --         (or vice versa) when you moved the gear handle is the gear_handle arg.
    -- STEP 7: Add the discovered arg number to this table, replacing "???"
    --         with the actual number (no quotes around the number).
    -- STEP 8: Send ARGS_RELOAD\n to 127.0.0.1:7780 to hot-reload this file.
    -- STEP 9: Verify in the next JSON packet that "args" contains the new arg.

}
