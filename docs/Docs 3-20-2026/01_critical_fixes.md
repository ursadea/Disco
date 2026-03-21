# Critical Fixes — Disco Flight Assistant
**Priority:** 🔴 Critical (system non-functional without these)  
**Fixes:** 1, 2, 3

Complete all three fixes before doing anything else. The application cannot receive DCS data, resolve voice commands, or execute sequences without them.

---

## Fix 1 — Wire `LoadAircraftIntents()` on DCS Connect

### Problem
`IntentPipeline::LoadAircraftIntents()` exists and correctly maps aircraft names to intent JSON files, but **nothing ever calls it at runtime**. As a result, `PhraseResolver` has zero entries and every voice command returns `IntentType::Unknown`, making the entire voice pipeline non-functional.

### Root Cause
`Application::InitializeIntentPipeline()` wires the ASR speech callback but never triggers intent loading. The `DCS_CONNECTION_CHANGE` event that fires when DCS connects (with the aircraft name) is handled only in `MainFrame` to update UI elements — there is no path from that event to `IntentPipeline`.

### Files to Edit
- `src/core/application.cpp`

### Step-by-Step Instructions

**Step 1.1 — Locate `InitializeIntentPipeline()`**

Open `src/core/application.cpp` and find the `Application::InitializeIntentPipeline()` method. It currently wires the ASR speech callback to `IntentPipeline::ProcessSpeech()`. Identify the end of this method.

**Step 1.2 — Add an immediate unconditional intent load (short-term fix)**

At the end of `InitializeIntentPipeline()`, after the speech callback is wired, add a call to load intents for the F-4E unconditionally. This makes the system functional immediately without waiting for a DCS connection event.

```cpp
// Temporary unconditional load — ensures F-4E intents are always available.
// Replace with the event-driven version in Step 1.3 for production.
if (intentPipeline_) {
    intentPipeline_->LoadAircraftIntents("F-4E-45MC");
    LOG_INFO("IntentPipeline: loaded F-4E-45MC intents at startup.");
}
```

**Step 1.3 — Add event-driven intent loading on DCS connect (production fix)**

Find the location in `application.cpp` where the `UIEventQueue` or `EventBus` subscriptions are registered (look for `DCS_CONNECTION_CHANGE` handler registrations or `eventBus_->Subscribe(...)` calls). Add a subscription that calls `LoadAircraftIntents()` when a non-empty aircraft name arrives:

```cpp
// Subscribe to DCS connection events to load aircraft-specific intents dynamically.
eventBus_->Subscribe(EventType::DCSConnectionChange, [this](const Event& e) {
    const std::string aircraft = e.GetStringPayload(); // e.g. "F-4E-45MC"
    if (!aircraft.empty() && intentPipeline_) {
        LOG_INFO("DCS connected with aircraft: " + aircraft + ". Loading intents.");
        intentPipeline_->LoadAircraftIntents(aircraft);
    }
});
```

> **Note for Copilot:** The exact `Event` API (payload accessor name, `EventType` enum value) must match the existing codebase. Search for other `eventBus_->Subscribe` call sites in `application.cpp` to copy the correct pattern.

**Step 1.4 — Remove the unconditional load from Step 1.2 (once Step 1.3 is confirmed working)**

After verifying the event-driven path works during a DCS session, remove the hardcoded `LoadAircraftIntents("F-4E-45MC")` call added in Step 1.2 to avoid double-loading.

**Step 1.5 — Build and verify**

Build the project and check `logs/disco.log` for:
- `"loaded F-4E-45MC intents at startup"` (Step 1.2 path), or
- `"DCS connected with aircraft: F-4E-45MC. Loading intents."` (Step 1.3 path)

Then speak a known F-4E command (e.g. `"gear up"`). The log should show a resolved `DirectControl` intent rather than `Unknown`.

---

## Fix 2 — Deploy DCS Lua Scripts

### Problem
The DCS connection light is red because `DiscoExport.lua` is not deployed to the correct location inside DCS's Saved Games folder, so no UDP packets ever arrive on port 7779. This is a deployment step, not a code change.

### Files Involved
- `dcs_scripts/Disco/DiscoExport.lua` — main export script
- `dcs_scripts/Disco/DiscoArguments.lua` — cockpit argument monitoring table
- `dcs_scripts/Export_lua_snippet.lua` — hook appended to DCS's `Export.lua`

### Step-by-Step Instructions

**Step 2.1 — Locate DCS Saved Games folder**

Open a File Explorer window and navigate to:
```
%USERPROFILE%\Saved Games\DCS\Scripts\
```
(For DCS Open Beta use `DCS.openbeta` instead of `DCS`.)

**Step 2.2 — Create the Disco subfolder**

Inside `Scripts\`, create a folder named `Disco` if it does not already exist:
```
%USERPROFILE%\Saved Games\DCS\Scripts\Disco\
```

**Step 2.3 — Copy the Lua scripts**

Copy these two files from the project repository into the folder created in Step 2.2:
- `dcs_scripts/Disco/DiscoExport.lua` → `...\Scripts\Disco\DiscoExport.lua`
- `dcs_scripts/Disco/DiscoArguments.lua` → `...\Scripts\Disco\DiscoArguments.lua`

**Step 2.4 — Append the hook to Export.lua**

Open `%USERPROFILE%\Saved Games\DCS\Scripts\Export.lua` in a text editor (create it if it doesn't exist). Append the full contents of `dcs_scripts/Export_lua_snippet.lua` from the project to the end of the file. The snippet contains a `-- DISCO FLIGHT ASSISTANT --` comment block that hooks `LuaExportStart`, `LuaExportAfterNextFrame`, `LuaExportBeforeNextFrame`, and `LuaExportStop`.

> **Important:** If Export.lua already contains hooks from other tools (e.g. DCS-BIOS, Helios), the snippet must chain them. Inspect `Export_lua_snippet.lua` to confirm it chains existing `LuaExportStart` etc. using the standard `local _prev... if _prev then _prev() end` pattern. If it does not, add chaining manually to avoid breaking other tools.

**Step 2.5 — Verify deployment**

Start DCS, load a mission with an F-4E, then check:
```
%USERPROFILE%\Saved Games\DCS\Logs\dcs.log
```
Search for `[DISCO]`. You should see lines like:
```
[DISCO] LuaExportStart: opened socket to 127.0.0.1:7779
[DISCO] LuaExportAfterNextFrame: sending telemetry
```
If you see `[DISCO] ERROR` lines instead, fix the reported Lua error before continuing.

**Step 2.6 — Confirm green connection light in Disco**

With DCS running and a mission loaded, the Connection tab in the Disco application should now show a **green** status light and display the aircraft name (`F-4E-45MC`).

---

## Fix 3 — Fix SequenceDefinition JSON Schema Mismatch

### Problem
`cold_start_f4e.json` and `f4e_rig_for_landing.json` use a `"type"/"id"` step schema:
```json
{ "type": "bios", "id": "BATTERY_PWR", "delay": 500 }
{ "type": "tts",  "text": "Battery on.",  "delay": 200 }
```
But `SequenceDefinition::LoadFromFile()` reads `"controlId"` and `"speak"` directly:
```json
{ "controlId": "BATTERY_PWR", "speak": "Battery on.", "preDelayMs": 200, "postDelayMs": 500 }
```
The loader reads the files without errors but produces steps with empty `controlId` and `speak` fields, so sequences execute no clicks and speak nothing.

**Recommended approach:** Update the C++ loader to accept both schemas (new and legacy), because rewriting the JSON files loses the `"type"` semantic distinction and the files may be maintained externally.

### Files to Edit
- `src/sequencing/SequenceDefinition.cpp`
- *(optionally)* `data/sequences/cold_start_f4e.json` and `data/sequences/f4e_rig_for_landing.json` if you prefer to migrate the JSON instead

### Step-by-Step Instructions (C++ loader approach — recommended)

**Step 3.1 — Open `SequenceDefinition.cpp` and find the step-parsing loop**

Locate the loop inside `SequenceDefinition::LoadFromFile()` that iterates over the `"steps"` JSON array. It likely reads each step object with something like:
```cpp
step.controlId = stepJson.value("controlId", "");
step.speak     = stepJson.value("speak", "");
step.preDelayMs  = stepJson.value("preDelayMs", 0);
step.postDelayMs = stepJson.value("postDelayMs", 0);
```

**Step 3.2 — Add legacy schema detection**

After reading `step.controlId`, add a fallback that checks for the legacy `"type"/"id"` format:
```cpp
// Primary schema: { "controlId": "...", "speak": "...", "preDelayMs": N, "postDelayMs": N }
step.controlId   = stepJson.value("controlId", "");
step.speak       = stepJson.value("speak", "");
step.preDelayMs  = stepJson.value("preDelayMs", 0);
step.postDelayMs = stepJson.value("postDelayMs", 0);

// Legacy schema fallback: { "type": "bios"/"tts", "id": "...", "text": "...", "delay": N }
if (step.controlId.empty() && stepJson.contains("type")) {
    const std::string type = stepJson.value("type", "");
    if (type == "bios") {
        step.controlId   = stepJson.value("id", "");
        step.postDelayMs = stepJson.value("delay", 0);
    } else if (type == "tts") {
        step.speak       = stepJson.value("text", "");
        step.postDelayMs = stepJson.value("delay", 0);
    }
}
```

**Step 3.3 — Confirm `SequenceStep` struct fields**

Verify that `SequenceStep` has `controlId`, `speak`, `preDelayMs`, and `postDelayMs` fields (check `src/sequencing/SequenceDefinition.h`). If field names differ, adjust the code in Step 3.2 to match the actual struct.

**Step 3.4 — Build and run a sequence smoke test**

Trigger the cold-start sequence via voice command or the debug panel. Check `logs/disco.log` for:
- Steps with a `controlId` should produce `COMMAND_SENT` log entries.
- Steps with a `speak` field should produce TTS output.

**Step 3.5 — (Optional) Migrate JSON files instead of patching the loader**

If you prefer to keep the C++ loader unchanged, rewrite the JSON files to the expected schema. For each step in `cold_start_f4e.json`:

| Legacy field | New field |
|---|---|
| `"type": "bios"` | *(remove, implied by controlId)* |
| `"id": "BATTERY_PWR"` | `"controlId": "BATTERY_PWR"` |
| `"type": "tts"` | *(remove)* |
| `"text": "Battery on."` | `"speak": "Battery on."` |
| `"delay": 500` | `"postDelayMs": 500` |

Apply the same transformation to `f4e_rig_for_landing.json`.

> **Note:** If both JSON files and the loader are updated, ensure you do not apply the change twice (both the legacy fallback in the loader AND the migrated JSON).

---

## Post-Critical Smoke Test Checklist

After completing all three fixes, perform this verification before moving to high-priority fixes:

- [ ] Build succeeds with zero errors and zero new warnings.
- [ ] `logs/disco.log` shows `"loaded F-4E-45MC intents"` on startup.
- [ ] DCS is running with an F-4E mission; connection light turns **green**.
- [ ] `logs/disco.log` shows `[DISCO]` Lua lines — no Lua errors.
- [ ] Speaking `"gear up"` logs a resolved `DirectControl` intent (not `Unknown`).
- [ ] Speaking `"start engine start checklist"` triggers the engine start checklist (ChecklistManager logs a `Start()` call).
- [ ] Triggering the cold-start sequence shows `COMMAND_SENT` log entries with correct `controlId` values.
