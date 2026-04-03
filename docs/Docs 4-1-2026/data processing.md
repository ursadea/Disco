# Disco Data Processing Plan — DCS I/O Pipeline

**Date:** April 1, 2026  
**Scope:** Fix all known data pipeline defects, enable voice→DCS command execution, enable state-reactive voice, and complete sequence step conditions.

---

## Overview

The Disco data pipeline has three layers:

| Layer | Direction | Status |
|---|---|---|
| DCS → Disco (telemetry) | Lua UDP → C++ JSON parse → `OwnshipState` | Structurally complete, one critical bug |
| Disco → DCS (commands) | Intent → command table → `SendClick` | Broken at two points |
| State-reactive voice | Polling loop → WSO callouts | Not implemented |

This plan addresses all three layers in eight phases, ordered by dependency.

---

## Phase 1 — Fix Aircraft Type Detection in Lua Telemetry

**Problem:** `LoGetSelfData()` returns `sd.Type` as a nested table (`{level1=1, level2=1, level3=16, level4=828}`) for many aircraft including the HeatBlur F-4E. Lua's `or` short-circuits on the first truthy value, so the table is selected, `tostring()` produces `"table: 0x..."`, and the aircraft factory fails to match any known type.

**File:** `dcs_scripts/Disco/DiscoExport.lua` line 399

**Change:** Replace line 399:
```lua
-- BEFORE:
acType = tostring(sd.Type or sd.typeName or sd.UnitType or sd.Name or "")

-- AFTER:
acType = (type(sd.Type)=="string" and sd.Type~="" and sd.Type)
      or tostring(sd.typeName or sd.UnitType or sd.Name or "")
```

**Verification:** No other `tostring()` calls in the file operate on potentially-table fields. This is the only production bug of this type.

**Impact:** Immediate fix for aircraft type detection. Flows through `DiscoExportInterface.cpp:337` → `AircraftFactory::Create()` → correct aircraft module selection.

---

## Phase 2 — Populate DiscoArguments.lua

**Problem:** `DISCO_MONITORED_ARGS` is an empty table. No cockpit switch states are being monitored or sent in telemetry `"args"` delta objects.

**File:** `dcs_scripts/Disco/DiscoArguments.lua`

**Change:** Replace the empty `DISCO_MONITORED_ARGS` table with:
```lua
DISCO_MONITORED_ARGS = {
    -- Gear & Hook
    [5]   = "gear_handle",     -- PNT_GEARHANDLE_PILOT (device 20: GEARANDHOOK)
    [974] = "hook_handle",     -- PNT_HOOK_HANDLE (device 20: GEARANDHOOK)

    -- Control Surfaces
    [222]  = "flap_handle",    -- PNT_PILOT_SLATS_SWITCH (device 25: CONTROLSURFACES)
    [2610] = "speedbrake",     -- throttle_R_mic_switch_help (device 25: CONTROLSURFACES)

    -- Weapons
    [247] = "master_arm",      -- PNT_MASTER_ARM (device 27: WEAPONS)

    -- RWR Interface (device 67: RWR_INTERFACE)
    -- NOTE: These are BUTTON inputs, not indicator lights.
    -- For RWR light detection (missile launch indicator, etc.),
    -- separate indicator arg numbers must be discovered.
    [390] = "rwr_power",       -- PNT_APR_SYSTEM_POWER_BUTTON
    [383] = "rwr_handoff",     -- PNT_APR_E_SAM_BUTTON
    [384] = "rwr_launch",      -- PNT_APR_MISSILE_LAUNCH_BUTTON
    [381] = "rwr_priority",    -- PNT_APR_I_SAM_BUTTON
    [382] = "rwr_search",      -- PNT_APR_G_SAM_BUTTON
    [385] = "rwr_low_alt",     -- PNT_APR_AAA_DEF_BUTTON
    [386] = "rwr_tgt_sep",     -- PNT_APR_AI_BUTTON
    [388] = "rwr_unknown",     -- PNT_APR_AAA_CGI_BUTTON
    [387] = "rwr_sys_test",    -- PNT_APR_G_LORO_BUTTON
}
```

**Caveats:**
- Arg 222 is the slats switch, not a separate flap handle (F-4E uses slats, not flaps)
- RWR args 381-390 are button inputs (`class: "BTN"`), not indicator lights. They detect when the pilot *presses* a button, not when an RWR display light illuminates. For RWR light-based callouts (e.g., "Missile launch!"), the actual indicator arg numbers must be discovered separately via Witchcraft or DEBUG_DUMP.
- Both Lua-side `DISCO_MONITORED_ARGS` entries AND C++ `RegisterArgument()` calls are required for callbacks to fire. See Phase 6.

**Verification:** All 14 arg numbers confirmed against `tools/DCS-Extractor/f-4e_disco_controls.json`.

---

## Phase 3 — Fix Intent→DCS Command Path (Two-Point Fix)

**Problem:** The voice→DCS command path is broken at TWO points, not one. Every DirectControl intent fails end-to-end.

### Failure Point 1: Validation Layer

`DirectControlMode::HandleIntent()` calls `aircraft_->ValidateControl(cmd.command_name, position)` at `direct_control_mode.cpp:91`.

- `cmd.command_name` comes from the intent JSON `"control"` field (e.g., `"GEAR_LEVER"`)
- `F4EModule` registers controls with lowercase names: `"gear"`, `"flaps"`, `"master_arm"`, `"hook"`, `"speed_brake"`
- `FindControl()` does an exact string match — `"GEAR_LEVER"` ≠ `"gear"`
- **Result: Validation fails immediately for all 13 DirectControl intents**

### Failure Point 2: Command Table Lookup

Even if validation passed, the action name is built as `"{control}_{value}"` (e.g., `GEAR_LEVER_DOWN`), but the command table key is `GEAR_DOWN`.

- 11 of 13 intents produce non-existent action names
- Only `FLAP_SWITCH_*` works because alias entries exist in the command table

### Solution: Three-Layer Naming Alignment

The fix must align names across three layers. The recommended approach is **Option A + validation fix**:

#### Step 3A — Rename intent `control` fields

**File:** `data/intents/f4e_intents.json`

Rename the `"control"` field in each DirectControl intent to match the command table prefix (without `_SW`, `_LEVER`, `_SWITCH` suffixes):

| Intent | Old `control` | New `control` |
|---|---|---|
| `gear_down`, `gear_up` | `GEAR_LEVER` | `GEAR` |
| `hook_down`, `hook_up` | `HOOK_LEVER` | `HOOK` |
| `flaps_down`, `flaps_half`, `flaps_up` | `FLAP_SWITCH` | `FLAPS` |
| `speed_brakes_open`, `speed_brakes_close` | `SPEED_BRAKE_SWITCH` | `SPEED_BRAKE` |
| `master_arm_on`, `master_arm_safe` | `MASTER_ARM_SW` | `MASTER_ARM` |
| `nav_lights_on`, `nav_lights_off` | `NAV_LIGHTS_SW` | `NAV_LIGHTS` |

This produces action names that match the command table keys exactly: `GEAR_DOWN`, `GEAR_UP`, `HOOK_DOWN`, `HOOK_UP`, `FLAPS_FULL`, `FLAPS_HALF`, `FLAPS_UP`, `SPEED_BRAKE_OUT`, `SPEED_BRAKE_IN`, `MASTER_ARM_ARM`, `MASTER_ARM_SAFE`, `NAV_LIGHTS_BRIGHT`, `NAV_LIGHTS_OFF`.

#### Step 3B — Fix validation layer

**File:** `src/modes/direct_control_mode.cpp`

The validation call at line 91 uses `cmd.command_name` (now `"GEAR"`, `"FLAPS"`, etc.) but the F4EModule expects lowercase names like `"gear"`, `"flaps"`.

**Option 1 (Recommended):** Normalize to lowercase before validation:
```cpp
std::string controlLower = cmd.command_name;
std::transform(controlLower.begin(), controlLower.end(),
              controlLower.begin(), ::tolower);
if (!aircraft_->ValidateControl(controlLower, position)) {
    std::cout << "[DirectControlMode] Invalid control: " << cmd.command_name << "\n";
    return true;
}
```

**Option 2:** Update F4EModule control registration to use uppercase names matching the intent `control` fields. This is more invasive and breaks the existing naming convention in the module.

**Option 3:** Add a mapping layer in `F4EModule::FindControl` that normalizes case internally. Cleanest long-term but requires touching the aircraft module interface.

**Recommendation:** Use Option 1 for Phase 3 (minimal change, localized). Consider Option 3 as a follow-up refactor.

#### Step 3C — Clean up command table aliases (optional)

**File:** `data/F4E_CommandTable.json`

After Step 3A, the `FLAP_SWITCH_UP`, `FLAP_SWITCH_HALF`, `FLAP_SWITCH_FULL` alias entries become redundant. They can be removed or kept as backward compatibility. No functional impact either way.

**Verification:** After changes, test each DirectControl intent:
1. `ValidateControl` returns `true`
2. `FindAction` returns a valid `CockpitAction`
3. `SendClick` sends correct `CLICK <deviceId> <cmdId> <value>` to DCS

---

## Phase 4 — Expand F4E_CommandTable.json

**Problem:** ~65% of F-4E systems are absent from the command table (engine, radar, autopilot, stability augmentation, pitot heat, canopy, countermeasures).

**File:** `data/F4E_CommandTable.json`

**Change:** Add the following entries to the `"actions"` object. Schema remains unchanged — no C++ modifications required.

### Engine Controls (device 24: ENGINECONTROLS)
```json
"ENGINE_L_MASTER_ON": { "deviceId": 24, "cmdId": 3001, "value": 1 },
"ENGINE_L_MASTER_OFF": { "deviceId": 24, "cmdId": 3001, "value": -1 },
"ENGINE_R_MASTER_ON": { "deviceId": 24, "cmdId": 3002, "value": 1 },
"ENGINE_R_MASTER_OFF": { "deviceId": 24, "cmdId": 3002, "value": -1 },
"ENGINE_L_START": { "deviceId": 24, "cmdId": 3003, "value": -1 },
"ENGINE_R_START": { "deviceId": 24, "cmdId": 3003, "value": 1 },
```

### Autopilot (device 9: INPUTCONTROLS)
```json
"AUTOPILOT_ON": { "deviceId": 9, "cmdId": 3016, "value": 1 },
"AUTOPILOT_OFF": { "deviceId": 9, "cmdId": 3016, "value": -1 },
"ALT_HOLD_ON": { "deviceId": 9, "cmdId": 3018, "value": 1 },
"ALT_HOLD_OFF": { "deviceId": 9, "cmdId": 3018, "value": -1 },
```

### Stability Augmentation (device 9: INPUTCONTROLS)
```json
"STAB_AUG_YAW_ON": { "deviceId": 9, "cmdId": 3010, "value": 1 },
"STAB_AUG_YAW_OFF": { "deviceId": 9, "cmdId": 3010, "value": -1 },
"STAB_AUG_ROLL_ON": { "deviceId": 9, "cmdId": 3012, "value": 1 },
"STAB_AUG_ROLL_OFF": { "deviceId": 9, "cmdId": 3012, "value": -1 },
"STAB_AUG_PITCH_ON": { "deviceId": 9, "cmdId": 3014, "value": 1 },
"STAB_AUG_PITCH_OFF": { "deviceId": 9, "cmdId": 3014, "value": -1 },
```

### Master Caution Reset (device 22: INDICATORSANDLIGHTS)
```json
"MASTER_CAUTION_RESET": { "deviceId": 22, "cmdId": 3001, "value": 1 },
```

### Radar Power (device 52: RADAR)
```json
"RADAR_POWER_UP": { "deviceId": 52, "cmdId": 3004, "value": 0.25 },
"RADAR_POWER_DOWN": { "deviceId": 52, "cmdId": 3004, "value": -0.25 },
```

### Pitot Heat (device 36: PITOTSTATIC)
```json
"PITOT_HEAT_ON": { "deviceId": 36, "cmdId": 3001, "value": 1 },
"PITOT_HEAT_OFF": { "deviceId": 36, "cmdId": 3001, "value": -1 },
```

### Canopy (device 23: CANOPYCONTROLS)
```json
"CANOPY_UNLOCK": { "deviceId": 23, "cmdId": 3002, "value": 1 },
```

### Countermeasures (device 5: COUNTERMEASURES)
```json
"COUNTERMEASURE_DISPENSE": { "deviceId": 5, "cmdId": 3012, "value": 1 },
```

**Note:** These command keys must be referenced by corresponding intent `control` + `value` combinations. When adding voice intents for these systems, ensure the naming follows the pattern established in Phase 3A.

**Verification:** Each new entry should be testable via `SendClick` with the correct `CLICK <deviceId> <cmdId> <value>` format.

---

## Phase 5 — Load f4e_queries.json

**Problem:** `data/intents/f4e_queries.json` exists with 5 QueryState intents (query_fuel, query_speed, query_altitude, query_heading, query_status) but is never loaded by `IntentPipeline::LoadAircraftIntents()`.

**File:** `src/core/IntentPipeline.cpp` (or `application.cpp` depending on architecture)

**Option A (Recommended):** Merge `f4e_queries.json` into `f4e_intents.json` as a single JSON array. Simplest change, single file load path.

**Option B:** Add a second load call in `LoadAircraftIntents()`:
```cpp
// After loading f4e_intents.json:
std::string queriesFile = "data/intents/f4e_queries.json";
if (std::filesystem::exists(queriesFile)) {
    resolver->LoadFromFile(queriesFile);
}
```

**Option C:** Change the file mapping to load both files:
```cpp
if (aircraft.find("F-4E") != std::string::npos) {
    resolver->LoadFromFile("data/intents/f4e_intents.json");
    resolver->LoadFromFile("data/intents/f4e_queries.json");
    return true;
}
```

**Recommendation:** Option C — keeps files separate (cleaner organization) and requires minimal code change. `PhraseResolver::LoadFromFile` appends entries, so loading twice is safe.

**Verification:** After loading, the 5 query intents should be matchable by the phrase resolver. Test with queries like "what's my fuel?", "what's my speed?", etc.

---

## Phase 6 — Register Argument Callbacks in C++

**Problem:** The argument callback registration block at `application.cpp:574` is commented out. No state-reactive voice responses are wired.

**File:** `src/core/application.cpp` lines 573-587

**Change:** Uncomment and expand the callback registration block:

```cpp
// Gear handle callback (arg 5)
exportInterface_->RegisterArgument(
    5, "gear_handle",
    [this](int argNum, float newVal, float oldVal) {
        bool isDown = (newVal > 0.5f);
        bool wasDown = (oldVal > 0.5f);
        if (isDown != wasDown) {
            logger_->Info("Gear handle changed: " + std::string(isDown ? "DOWN" : "UP"));
            // TODO: Call m_wsoResponder->OnGearStateChanged(isDown)
        }
    });

// Master arm callback (arg 247)
exportInterface_->RegisterArgument(
    247, "master_arm",
    [this](int argNum, float newVal, float oldVal) {
        bool isArm = (newVal > 0.5f);
        bool wasArm = (oldVal > 0.5f);
        if (isArm != wasArm) {
            logger_->Info("Master arm changed: " + std::string(isArm ? "ARM" : "SAFE"));
        }
    });

// RWR launch button callback (arg 384)
// NOTE: This detects button press, not missile launch indicator light.
// For actual RWR light detection, discover the indicator arg number.
exportInterface_->RegisterArgument(
    384, "rwr_launch",
    [this](int argNum, float newVal, float oldVal) {
        bool isPressed = (newVal > 0.5f);
        bool wasPressed = (oldVal > 0.5f);
        if (isPressed && !wasPressed) {
            logger_->Info("RWR launch button pressed");
            // TODO: Call m_wsoResponder->OnLaunchButtonPressed()
        }
    });
```

**Important:** The RWR callback for arg 384 detects the *button press*, not the missile launch indicator light. For actual RWR light-based callouts, the indicator arg numbers must be discovered and registered separately.

**Dependency:** Requires Phase 2 (DiscoArguments.lua populated) to be complete. Both sides must agree on monitored arg numbers.

---

## Phase 7 — Implement State Monitoring Loop in MainLoop

**Problem:** `Application::MainLoop()` at `application.cpp:447` is a bare 60 FPS sleep stub. No telemetry state is being polled for reactive behavior.

**File:** `src/core/application.cpp` lines 447-470

**Change:** Replace the Phase 0 stub with a polling loop that reads `dcs_->GetCurrentState()`:

```cpp
void Application::MainLoop() {
    constexpr int target_fps = 60;
    constexpr auto frame_time = std::chrono::milliseconds(1000 / target_fps);

    // Throttle state checks to avoid spamming voice
    auto lastWarningCheck = std::chrono::steady_clock::now();
    constexpr auto warning_interval = std::chrono::seconds(5);

    while (state_ == ApplicationState::RUNNING && !shutdown_requested_) {
        auto frame_start = std::chrono::steady_clock::now();

        // Process UI events
        ProcessEvents();

        // State-reactive monitoring (throttled)
        auto now = std::chrono::steady_clock::now();
        if (now - lastWarningCheck >= warning_interval && dcs_ && dcs_->IsConnected()) {
            const auto& state = dcs_->GetCurrentState();

            // Master warning
            if (state.master_warning) {
                logger_->Warn("Master warning active");
                // TODO: m_wsoResponder->OnMasterWarning()
            }

            // Stall warning
            if (state.stall_warning) {
                logger_->Warn("Stall warning!");
                // TODO: m_wsoResponder->OnStallWarning()
            }

            // Engine failures
            if (state.eng_l_failure) {
                logger_->Error("Left engine failure!");
                // TODO: m_wsoResponder->OnEngineFailure("left")
            }
            if (state.eng_r_failure) {
                logger_->Error("Right engine failure!");
                // TODO: m_wsoResponder->OnEngineFailure("right")
            }

            // Low fuel
            if (state.fuel_int_kg < 500.0f) {
                logger_->Warn("Low fuel: " + std::to_string(state.fuel_int_kg) + " kg");
                // TODO: m_wsoResponder->OnLowFuel(state.fuel_int_kg)
            }

            // G-limit caution (F-4E limit: 7.33G clean, lower with stores)
            if (state.gz > 7.0f) {
                logger_->Warn("G-limit caution: " + std::to_string(state.gz) + "G");
                // TODO: m_wsoResponder->OnGLimitCaution(state.gz)
            }

            lastWarningCheck = now;
        }

        // Sleep to maintain target frame rate
        auto frame_end = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(frame_end - frame_start);

        if (elapsed < frame_time) {
            std::this_thread::sleep_for(frame_time - elapsed);
        }
    }

    logger_->Info("Exiting main loop");
}
```

**Design notes:**
- Warning checks are throttled to every 5 seconds to avoid voice spam
- Thresholds (fuel: 500 kg, G-limit: 7.0G) should be configurable via JSON in a future iteration
- The `// TODO` hooks are placeholders for WSO responder integration when the WSO AI is wired
- `ProcessEvents()` call added to handle UI event queue (previously absent)

---

## Phase 8 — Implement SequenceRunner Step Conditions

**Problem:** `SequenceRunner.cpp:145` has a TODO for arg-gated wait conditions. Checklist steps cannot wait for cockpit state changes (e.g., "wait until gear is down before proceeding").

**File:** `src/sequencing/SequenceRunner.cpp` lines 142-147

**Change:** Replace the TODO with actual condition checking:

```cpp
if (step.condition.has_value() && dcs_) {
    const auto& condition = step.condition.value();
    if (condition.argNum > 0) {
        double val = dcs_->GetArgumentValue(condition.argNum);
        // Condition is satisfied when value meets or exceeds threshold
        if (val < condition.threshold) {
            return false; // not ready yet, stay on this step
        }
    }
}
```

**How it works:**
- Each sequence step can define a `condition` with `argNum` and `threshold`
- The runner polls the arg value each frame
- When `val >= threshold`, the condition is satisfied and the step proceeds
- If the condition is not met, the runner returns `false` and stays on the current step

**Example checklist step:**
```json
{
    "step": "Lower gear",
    "action": "GEAR_DOWN",
    "condition": { "argNum": 5, "threshold": 0.9 }
}
```

This waits until arg 5 (gear handle) reads >= 0.9 before proceeding to the next step.

---

## Dependency Graph

```
Phase 1 (Lua type fix) ──────────────────────────────────→ Independent
Phase 2 (DiscoArguments.lua) ────────────────────────────→ Independent
Phase 3 (Intent→Command fix) ────────────────────────────→ Independent
Phase 4 (Command table expand) ──────────────────────────→ Independent
Phase 5 (Load queries) ──────────────────────────────────→ Independent
Phase 6 (Arg callbacks) ─────────────────────────────────→ Requires Phase 2
Phase 7 (MainLoop polling) ──────────────────────────────→ Requires Phase 6
Phase 8 (Sequence conditions) ───────────────────────────→ Requires Phase 2
```

Phases 1-5 are independent and can be done in parallel. Phases 6-8 depend on Phase 2 being complete.

---

## Work Order (Recommended Sequence)

| # | Phase | Files | Type | Effort |
|---|---|---|---|---|
| 1 | Fix `sd.Type` bug | `DiscoExport.lua:399` | Lua (1 line) | 5 min |
| 2 | Populate `DiscoArguments.lua` | `DiscoArguments.lua` | Lua (data) | 10 min |
| 3A | Rename intent control fields | `f4e_intents.json` | JSON (data) | 10 min |
| 3B | Fix validation layer | `direct_control_mode.cpp:91` | C++ (logic) | 15 min |
| 4 | Expand command table | `F4E_CommandTable.json` | JSON (data) | 20 min |
| 5 | Load f4e_queries.json | `IntentPipeline.cpp` | C++ (1-3 lines) | 5 min |
| 6 | Register arg callbacks | `application.cpp:574` | C++ (callbacks) | 30 min |
| 7 | Implement MainLoop polling | `application.cpp:447` | C++ (logic) | 30 min |
| 8 | Implement sequence conditions | `SequenceRunner.cpp:145` | C++ (3 lines) | 10 min |

**Total estimated effort:** ~2.5 hours

---

## Testing Strategy

### After Phase 1
- Launch DCS with F-4E, verify `"ac"` field in telemetry packets reads `"F-4E-45MC"` not `"table: 0x..."`
- Verify `AircraftFactory::Create()` returns a valid F4EModule

### After Phase 3
- Test each DirectControl intent via voice or direct invocation
- Verify `ValidateControl` returns `true`
- Verify `FindAction` returns valid `CockpitAction`
- Verify `SendClick` sends correct UDP packet to DCS
- Verify cockpit controls respond in DCS

### After Phase 5
- Test query intents: "what's my fuel?", "what's my speed?", "what's my altitude?", "what's my heading?", "status report"
- Verify phrase resolver matches query intents

### After Phase 6-7
- Toggle gear handle in cockpit, verify callback fires and logs
- Toggle master arm, verify callback fires
- Trigger stall warning in DCS, verify MainLoop detects and logs
- Verify warning throttling works (no spam)

### After Phase 8
- Run a checklist sequence with arg-gated steps
- Verify steps wait for conditions before proceeding

---

## Known Open Items (Out of Scope)

1. **RWR indicator light arg numbers:** The RWR args 381-390 are button inputs. The actual indicator light arg numbers (for detecting missile launches, SAM activity, etc. on the RWR display) must be discovered separately via Witchcraft or DEBUG_DUMP and registered as additional callbacks.

2. **WSO Responder integration:** The `// TODO: m_wsoResponder->...` hooks in Phases 6-7 are placeholders. Actual voice callout logic requires the WSO AI subsystem to be wired.

3. **Configurable thresholds:** Fuel warning (500 kg) and G-limit (7.0G) thresholds in Phase 7 are hardcoded. Should be moved to JSON config in a future iteration.

4. **Additional aircraft support:** This plan is F-4E specific. Other aircraft modules will need their own intent files, command tables, and arg mappings.

5. **Command table alias cleanup:** The `FLAP_SWITCH_*` alias entries in `F4E_CommandTable.json` become redundant after Phase 3A. Can be removed or kept for backward compatibility.
