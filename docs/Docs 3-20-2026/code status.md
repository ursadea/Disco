# Disco Flight Assistant — Code Status Report
**Date:** 3-20-2026  
**Branch:** master  
**Build:** C++20 / MSVC / CMake 4.2.3 / Ninja / x64-release  
**Observed symptoms at time of report:**
- DCS connection light stays **red** (not connected)
- Checklists run with **no response**

---

## Table of Contents
1. [Architecture Overview](#1-architecture-overview)
2. [What Is Fully Implemented](#2-what-is-fully-implemented)
3. [What Is Partially Implemented](#3-what-is-partially-implemented)
4. [What Is Not Implemented](#4-what-is-not-implemented)
5. [Root Cause Analysis: Red Connection Light](#5-root-cause-analysis-red-connection-light)
6. [Root Cause Analysis: Checklist No Response](#6-root-cause-analysis-checklist-no-response)
7. [Data Files Status](#7-data-files-status)
8. [Test Coverage](#8-test-coverage)
9. [Prioritized Fix List](#9-prioritized-fix-list)

---

## 1. Architecture Overview

Disco is a voice-controlled DCS World copilot assistant. The system is divided into the following layers:

```
┌─────────────────────────────────────────────────────────────────┐
│  DiscoApp (wxWidgets entry point)                                │
│  MainFrame ── 5 tabs: Connection / Mode / Checklist / Sound / Debug │
└──────────────────────────┬──────────────────────────────────────┘
                           │ owns
┌──────────────────────────▼──────────────────────────────────────┐
│  disco::Application                                              │
│  ├── ConfigManager      (config.json loader)                    │
│  ├── LogManager         (file + console log)                    │
│  ├── EventBus           (publish/subscribe)                     │
│  ├── UIEventQueue       (thread-safe queue → wxTimer drain)     │
│  │                                                              │
│  ├── VoiceManager       (DISCO_HAS_AUDIO gate)                  │
│  │   ├── DiscoASR       (Sherpa-ONNX + Silero VAD)             │
│  │   └── DiscoTTS       (Piper VITS)                           │
│  │                                                              │
│  ├── DiscoExportInterface  (UDP 7779 ← DCS, 7780 → DCS)        │
│  ├── DiscoCommandTable     (F4E_CommandTable.json)              │
│  │                                                              │
│  ├── ConversationSubsystem (legacy, partially bypassed)         │
│  ├── IntentPipeline        (DISCO_HAS_DCS + DISCO_HAS_AUDIO)   │
│  │   └── PhraseResolver    (f4e_intents.json)                  │
│  │                                                              │
│  ├── ModeController                                             │
│  │   └── DirectControlMode → DiscoExportInterface.SendClick()  │
│  ├── InformationMode    (telemetry query handler)               │
│  │                                                              │
│  ├── ChecklistManager   (challenge-response runner)             │
│  ├── ChecklistLibrary   (loads data/checklists/*.json)          │
│  └── SequenceRunner     (timed DCS click sequences)             │
└─────────────────────────────────────────────────────────────────┘
                           ▲ UDP
┌──────────────────────────┴──────────────────────────────────────┐
│  DCS World (Saved Games\DCS\Scripts\Export.lua)                 │
│  └── DiscoExport.lua   (20 Hz JSON telemetry → port 7779)      │
│      DiscoArguments.lua (cockpit arg monitoring table)          │
└─────────────────────────────────────────────────────────────────┘
```

**Build feature flags** (set in cmake/feature_libraries.cmake):
| Flag | Value | Effect |
|------|-------|--------|
| `DISCO_HAS_DCS` | ON (always) | DCS subsystems compiled in |
| `DISCO_HAS_AUDIO` | ON when `DISCO_BUILD_AUDIO=ON` AND miniaudio found | Voice pipeline compiled in |
| `DISCO_BUILD_AUDIO` | ON by default | Enables audio library |

Both flags must be defined for `IntentPipeline`, `SequenceRunner`, `ChecklistManager`, and `ModeController` to be created at runtime.

---

## 2. What Is Fully Implemented

### 2.1 Application Lifecycle
- **`disco::Application`** — init/run/shutdown state machine with top-level exception handling.
- **`ConfigManager`** — loads `data/config/config.json` via nlohmann/json. Supports typed `Get<T>()` with defaults.
- **`LogManager`** — file + stdout logging with runtime level control.
- **`EventBus`** — publish/subscribe event bus for internal events.
- **`UIEventQueue`** — thread-safe SPSC queue drained by a 33 ms wxTimer on the main thread.

### 2.2 UI (wxWidgets)
- **`DiscoApp`** — wxApp entry point using `wxIMPLEMENT_APP`. Constructs `Application`, creates `MainFrame`, handles `OnExit`.
- **`MainFrame`** — 5-tab notebook (Connection, Mode, Checklist, Sound, Debug). Menu bar with File/View/Help. Light/Dark theme saved to registry. 30 fps UIEvent drain with adaptive batch cap (50–1000 events/tick).
- **`DiscoConnectionPanel`** — status light (green/red), aircraft module label, port display.
- **`DiscoModePanel`** — mode display and switching UI (UI only).
- **`ChecklistPanel`** — checklist item list view.
- **`DiscoSoundPanel`** — audio device/volume controls (UI only).
- **`DiscoDebugPanel`** — debug command injection, received/sent log windows.
- **`MonitorPanel`** — transcript, ASR result, DCS connection, TTS status.
- All UI events dispatched through `DispatchUIEvent()`: `DCS_CONNECTION_CHANGE`, `TRANSCRIPT_UPDATE`, `CHECKLIST_UPDATE`, `SEQUENCE_UPDATE`, `ASR_CONFIDENCE`, `TTS_STATE_UPDATE`, `COMMAND_SENT`.

### 2.3 DCS Export Interface
- **`DiscoExportInterface`** — fully implemented. Binds UDP socket on port 7779 (receive) and opens a UDP send socket to port 7780. Runs a receive thread with 100 ms timeout for heartbeat checking.
- **JSON packet parsing** — reads `t` (model time), `ias`, `tas`, `mach`, `alt`, `agl`, `vs`, `hdg`, `aoa`, `accel`, `fuel_int`, `fuel_ext`, `rpm_l`, `rpm_r`, `ac` (aircraft type), and delta `args` (monitored cockpit arguments).
- **Heartbeat / disconnect detection** — 3000 ms default timeout. Posts `UIEvent::DCSConnectionChange` on connect and disconnect.
- **`SendClick()`** — sends `"CLICK <deviceId> <cmdId> <value>\n"` datagram to port 7780. Posts `COMMAND_SENT` UI event.
- **Aircraft name change detection** — fires another `DCSConnectionChange` event when aircraft changes while connected.

### 2.4 DiscoExport.lua (DCS Plugin)
- **Fully implemented** and ready to deploy.
- `LuaExportStart()` — opens outbound UDP to 127.0.0.1:7779, binds inbound on 7780, loads `DiscoArguments.lua`, pre-populates argument cache.
- `LuaExportAfterNextFrame()` — rate-limited 20 Hz JSON telemetry send with all flight data fields.
- `LuaExportBeforeNextFrame()` — non-blocking 10-command-per-frame drain of the inbound command queue.
- Command processing: `CLICK`, `ARGS_RELOAD`, `DEBUG_DUMP`, `PING` all handled.
- `LuaExportStop()` — cleans up sockets.
- Aircraft type identification via `LoGetSelfData()` with SP fallback via `LoGetWorldObjects()`.

### 2.5 DiscoCommandTable
- **`DiscoCommandTable`** — loads `data/F4E_CommandTable.json`. Parses `deviceId`, `cmdId`, `value`, `description` per click. Supports multi-click actions (e.g. guarded switches).
- **F4E_CommandTable.json** — contains 44 verified click definitions across devices: GEARANDHOOK (dev 20), CONTROLSURFACES (dev 25), WEAPONS (dev 27), RWR_INTERFACE (dev 67), EXTERIOR_LIGHTS (dev 69).
  - Gear up/down, hook up/down, anti-skid, speed brake (3-position), flaps (3-position), master arm, RWR handoff/launch/unknown, nav/strobe/formation lights, IFF transponder, etc.

### 2.6 Voice Engine (ASR + TTS)
- **`DiscoASR`** — VAD + Zipformer offline ASR via Sherpa-ONNX C API. Silero VAD with configurable threshold (0.5), utterance commit on 0.15 s silence, max 8 s utterance. Worker thread decodes queued utterances. `FeedAudio()` and `FlushUtterance()` thread-safe.
- **`DiscoTTS`** — Piper VITS synthesis via Sherpa-ONNX. Synchronous synthesis → miniaudio playback.
- **`VoiceManager`** — owns DiscoASR and DiscoTTS. `Initialize()` wires ASR result callback to `SpeechCallback` (set by `IntentPipeline`). Posts `ASR_CONFIDENCE` and `TTS_STATE_UPDATE` UI events.
- **Models present on disk:**
  - ASR: `voice_engine/models/asr/sherpa-onnx-zipformer-en-2023-04-01/` — encoder/decoder/joiner (.onnx and .int8.onnx), tokens.txt.
  - VAD: `voice_engine/models/vad/silero_vad.onnx`
  - TTS: `voice_engine/models/tts/vits-piper-en_US-joe-medium/en_US-joe-medium.onnx`

### 2.7 Intent Pipeline
- **`IntentPipeline`** — receives every ASR transcript. Routes to: active checklist first → `PhraseResolver.Resolve()` → `Dispatch()`.
- **`PhraseResolver`** — word-level Jaccard similarity with exact/substring bonuses. Score threshold 0.6. Thread-safe load/resolve.
- **Dispatch routing:** `DirectControl → DirectControlMode`, `RunSequence → SequenceRunner`, `StartChecklist → ChecklistManager`, `AbortChecklist → ChecklistManager.Abort()`, `QueryState → InformationMode`, `Unknown → "I didn't catch that"`.
- **Confidence gate:** transcripts below 0.55 get `"Say again?"` without resolving.

### 2.8 DirectControlMode
- **`DirectControlMode`** — handles `CommandIntent`. Validates against `F4EModule`, looks up action name `"{CONTROL}_{POSITION}"` in `DiscoCommandTable`, calls `DiscoExportInterface::SendClick()` for each click in the action.
- **`F4EModule`** — full catalog of F-4E controls (gear, flaps, speedbrake, hook, master arm, weapons, RWR, lights, etc.) and weapons. `ValidateControl()` confirms name and position are valid.
- **`ModeController`** — registers `DirectControlMode`, handles `HandleIntent()` / `GenerateResponse()`.

### 2.9 Checklist System
- **`ChecklistManager`** — challenge-response runner. `Start()` speaks preamble, fires first item via detached thread. `HandleInput()` checks acknowledgment with generic aviation vocab matching, advances or retries. `Abort()` available.
- **`ChecklistDefinition`** — loads from JSON. Supports `id`, `name`, `aircraft`, `preamble`, and `items[]` with `challenge` / `response` fields.
- **`ChecklistLibrary`** — scans `data/checklists/` directory and pre-loads all valid checklist JSON files.
- **Checklist files present:** `f4e_engine_start.json` (7 items), `landing_checklist_f4e.json`, `F-4E_CheckLists.json`.

### 2.10 Sequence Runner
- **`SequenceRunner`** — runs ordered `SequenceStep` list on a background thread. Each step: pre-delay → condition check → `commandTable->FindAction()` → `SendClick()` → optional TTS speak → post-delay. Pause/Resume/Abort via `atomic<State>` + condition variable.
- **Sequence files present:** `cold_start_f4e.json`, `f4e_rig_for_landing.json`.

### 2.11 Information Mode
- **`InformationMode`** — 9 query handlers (fuel, speed, altitude, heading, vertical speed, G-force, engines, aircraft, status). All read live data from `DiscoExportInterface::GetCurrentState()`. Converts from SI to aviation units (kts, ft, fpm, degrees, lbs).

### 2.12 Installer / Uninstaller
- Fully implemented with copy-to-temp-relaunch pattern for reliable self-deletion (as of the installbugs merge).

---

## 3. What Is Partially Implemented

### 3.1 Intent Loading — `LoadAircraftIntents()` Is Never Called
**Status: Implemented but not wired.**

`IntentPipeline::LoadAircraftIntents()` exists and correctly maps `"F-4E-45MC"` → `data/intents/f4e_intents.json`. However, **nothing calls this method at runtime**. Search across all `.cpp`/`.h` files finds zero call sites other than the declaration.

The intended trigger is: DCS connects → `DCS_CONNECTION_CHANGE` event fires with aircraft name → application calls `LoadAircraftIntents()`. This wiring was never completed.

**Result:** `PhraseResolver` has no entries loaded at runtime. Every voice command resolves to `IntentType::Unknown`. The pipeline says `"I didn't catch that"` for every utterance.

### 3.2 f4e_queries.json — Exists But Not Loaded
`data/intents/f4e_queries.json` contains 5 `QueryState` intents (fuel, speed, altitude, heading, status). `f4e_intents.json` contains 0 `QueryState` entries. The queries file is never referenced anywhere in the C++ code — `LoadAircraftIntents()` only maps to `f4e_intents.json`. So telemetry queries are unreachable even when the resolver is loaded.

### 3.3 DiscoArguments.lua — All Argument Numbers Are Placeholders
`DiscoArguments.lua` has `DISCO_MONITORED_ARGS = {}` — all F-4E RWR argument entries are **commented out** with `[???]` placeholder numbers. The Witchcraft discovery procedure described in comments has not been run. Until real argument numbers are filled in, the `args` field in every JSON packet will always be empty `{}`, and `RegisterArgument()` / argument callbacks in `DiscoExportInterface` are non-functional.

### 3.4 SequenceCondition Guard — Stubbed
In `SequenceRunner::ExecuteStep()`:
```cpp
if (step.condition.has_value() && dcs_) {
    // TODO Phase 6: check dcs_->GetArgumentValue(condition.argNum) >= condition.threshold
    (void)step.condition;
}
```
All condition-guarded steps are skipped silently. Sequences execute unconditionally regardless of cockpit state.

### 3.5 config.json — DCS Port Keys Missing / Wrong
`data/config/config.json` has:
```json
"dcs": {
  "host": "127.0.0.1",
  "send_port": 7778,         ← wrong key name, wrong port
  "receive_port": 5010,       ← wrong key name, wrong port
  ...
}
```
The application reads `config_->Get<int>("dcs.export_port", 7779)` and `"dcs.command_port"` — **neither key exists in config.json**. The code falls back to hardcoded defaults (7779, 7780) which happen to be the correct ports. The config.json keys are dead/misleading but the system works via fallback. The `DCSManager` class reads `send_port` / `receive_port` but `DCSManager` is not instantiated — `DiscoExportInterface` is used instead.

### 3.6 ConversationSubsystem / PatternMatcher — Legacy Parallel System
A full older conversation pipeline exists (`ConversationSubsystem`, `PatternMatcher`, `IntentResolver`, `ConversationManager`, `PatternLoader`). These are initialized but their output is **not wired to the IntentPipeline**. `VoiceManager` now routes ASR results via `SetSpeechCallback()` directly to `IntentPipeline::ProcessSpeech()`. The old system runs but its handlers produce no effect. The `data/patterns/` files (`common_patterns.json`, `f4e_commands.json`) are loaded into `ConversationSubsystem` but the results go nowhere.

### 3.7 DCSManager — Compiled But Not Instantiated
`DCSManager` (src/dcs/dcs_manager.h/cpp) is the old DCS-BIOS style connection manager. It is compiled into `disco_core_dcs` but `Application` never instantiates it. `DiscoExportInterface` replaced it. `DCSManager` is dead code.

### 3.8 RWR Argument Registration — Commented Out
In `Application::InitializeExportInterface()`, the planned `RegisterArgument()` calls for RWR lights are in a large `/* ... */` block. Nothing registers any arguments at startup.

---

## 4. What Is Not Implemented

### 4.1 Aircraft Intent Auto-Loading on DCS Connect
**The single largest gap.** When `DiscoExportInterface` posts a `DCS_CONNECTION_CHANGE` event with the aircraft name, nothing in the application reads it and calls `IntentPipeline::LoadAircraftIntents()`. The `MainFrame::DispatchUIEvent()` handler for `DCS_CONNECTION_CHANGE` only updates the UI panel and `MonitorPanel` — it has no path to the `IntentPipeline`.

Without this, **no voice commands ever resolve to an action**.

### 4.2 Aircraft-Triggered Command Table Loading
When the aircraft changes (or on first connect), the correct `F4E_CommandTable.json` should be verified/reloaded for the active aircraft. Currently the command table is loaded once at startup unconditionally and is hardcoded to `F4E_CommandTable.json`.

### 4.3 SequenceDefinition JSON Schema Mismatch
`cold_start_f4e.json` uses `"type": "bios"` and `"id": "BATTERY_PWR"` step format. `SequenceDefinition::LoadFromFile()` reads `controlId` (not `"id"`) and there is no `"type"` field — it reads `speak` and `controlId` directly. The JSON files use a different schema than the C++ loader expects. The sequences will load (returning a `SequenceDefinition` with mostly empty steps) but will not execute any cockpit clicks.

### 4.4 PTT (Push-to-Talk) Not Implemented
`config.json` has `"activation_mode": "ptt"` but there is no push-to-talk key binding anywhere in the codebase. ASR runs continuously with VAD triggering. A PTT mode class or keybind is never created.

### 4.5 Mode Switching via Voice Not Implemented
`ModeController::SwitchMode()` exists but there are no voice intents mapped to mode-switching phrases in any intent file. The Mode tab in the UI has no backend wiring to switch the active mode.

### 4.6 F-14 Support — Stub Only
`f14_intents.json` exists in `data/intents/` (referenced in `IntentPipeline::LoadAircraftIntents()` mapping), but was not observed in the file listing. The F-14 aircraft module is not implemented (only `F4EModule` exists). No command table for F-14.

### 4.7 Emergency Checklists
`F-4E_CheckLists.json` exists but was not inspected for completeness. No emergency procedure handling logic exists beyond what the generic `ChecklistManager` provides.

### 4.8 Condition Guards in Sequences (Phase 6)
As noted in §3.4, `SequenceCondition` structs are parsed from JSON but the evaluation code is a TODO stub. State-aware sequences (e.g. "wait for RPM > 65% before advancing") are not functional.

### 4.9 DiscoSoundPanel Backend
`DiscoSoundPanel` (Sound tab) has the UI widgets but no backend wiring to `VoiceManager` for mic/speaker device selection or volume control.

### 4.10 ConfigPanel Backend
`ConfigPanel` has configuration UI but no read/write path to `ConfigManager`. Settings shown are not persisted.

### 4.11 Help Menu
`ID_HELP_COMMANDS` and `ID_HELP_DOCS` menu items are bound but their handler just calls `OnMenuHelp()` which is likely a stub.

---

## 5. Root Cause Analysis: Red Connection Light

**The connection light is red because `DiscoExport.lua` is not running inside DCS, OR it is running but not sending to the correct port/address.**

Trace the failure path:

1. `DiscoExportInterface::StartListening(7779, "127.0.0.1", 7780)` binds a UDP socket on `INADDR_ANY:7779` at application startup. This part works — it runs unconditionally in `InitializeExportInterface()`.

2. `ReceiveThreadFunc()` blocks on `recv()` with a 100 ms timeout. After each timeout, `CheckHeartbeat()` runs. If `m_connected` is already false, nothing happens. If no packet ever arrives, `m_connected` stays false permanently.

3. **`SetConnected(true, ...)` is only called when a packet is received.** If no UDP datagrams arrive on port 7779, the connection light stays red forever.

**Likely causes (in order of probability):**

| # | Cause | How to verify |
|---|-------|---------------|
| 1 | `DiscoExport.lua` not deployed to `Saved Games\DCS\Scripts\Disco\` | Check if files exist there |
| 2 | `Export_lua_snippet.lua` content not added to `Saved Games\DCS\Scripts\Export.lua` | Open Export.lua and look for `-- DISCO FLIGHT ASSISTANT --` block |
| 3 | DCS scripts are running but a Lua error prevents execution | Check `%USERPROFILE%\Saved Games\DCS\Logs\dcs.log` for `[DISCO]` error lines |
| 4 | Windows Firewall blocking UDP port 7779 | Test with `netstat -ano` or temporarily disable firewall |
| 5 | DCS running as a different user (admin vs. normal) causing loopback block | Both apps must run at the same privilege level |

**Secondary issue:** Even if Lua is deployed correctly, `LoGetSelfData()` field names vary between DCS versions. If the aircraft type field is wrong, `aircraftType` will be empty — but the connection light will still turn green as long as packets arrive.

---

## 6. Root Cause Analysis: Checklist No Response

**The checklist system produces no speech response because `IntentPipeline` has no phrases loaded, so no `StartChecklist` intent is ever recognized.**

Full execution trace:

1. User speaks a checklist trigger phrase (e.g. "start engine start checklist").
2. `DiscoASR` decodes the audio → fires `SpeechCallback` with `(text, 1.0f)`.
3. `IntentPipeline::ProcessSpeech(text, 1.0f)` runs. Confidence ≥ 0.55, passes gate.
4. `ChecklistManager::GetState()` is `Idle`, so checklist first-refusal is skipped.
5. `PhraseResolver::Resolve(text)` runs — **but `entries_` is empty because `LoadAircraftIntents()` was never called**.
6. `Resolve()` returns `IntentType::Unknown`.
7. `HandleUnknown()` calls `Speak("I didn't catch that. Say again?")`.

**Even if the user hears "I didn't catch that"** (which requires TTS to work), the checklist never starts.

**Secondary issue:** Even if intents were loaded and `StartChecklist` resolved, `ChecklistManager::Start()` calls `Speak()` which routes to `VoiceManager::Speak()`. If `VoiceManager` failed to initialize (model path wrong, audio device issue), TTS is silent. The checklist still advances internally but the pilot hears nothing.

**The fix requires two changes:**
1. Call `intentPipeline_->LoadAircraftIntents("F-4E-45MC")` — either at startup (hardcoded) or when `DCS_CONNECTION_CHANGE` fires with the aircraft name.
2. Ensure `VoiceManager` initialized successfully (check `logs/disco.log` for `"Voice pipeline initialized"`).

---

## 7. Data Files Status

| File | Status | Notes |
|------|--------|-------|
| `data/config/config.json` | ⚠️ Partial | Port key names wrong (`send_port`/`receive_port`); code falls back to correct defaults. `asr.engine=whisper` is meaningless (actual engine is Sherpa-ONNX). |
| `data/F4E_CommandTable.json` | ✅ Complete | 44 click definitions, verified device/cmd IDs. |
| `data/intents/f4e_intents.json` | ✅ Complete | 27 intents: 13 DirectControl, 12 StartChecklist, 1 RunSequence, 0 QueryState. |
| `data/intents/f4e_queries.json` | ⚠️ Orphaned | 5 QueryState intents exist but the file is never loaded by any C++ code. |
| `data/intents/f14_intents.json` | ⚠️ Unknown | Referenced in code mapping but file may not exist; F-14 module not implemented. |
| `data/checklists/f4e_engine_start.json` | ✅ Complete | 7 challenge/response items. |
| `data/checklists/landing_checklist_f4e.json` | ✅ Present | Not fully inspected. |
| `data/checklists/F-4E_CheckLists.json` | ⚠️ Unknown | Not inspected for schema compliance. |
| `data/sequences/cold_start_f4e.json` | ❌ Schema mismatch | Uses `"type"/"id"` fields; C++ loader reads `controlId`/`speak` directly. Steps will not execute clicks. |
| `data/sequences/f4e_rig_for_landing.json` | ❌ Likely same mismatch | Not inspected but same format expected. |
| `data/patterns/common_patterns.json` | ⚠️ Orphaned | Loaded into legacy `ConversationSubsystem`, not used by `IntentPipeline`. |
| `data/patterns/f4e_commands.json` | ⚠️ Orphaned | Same. |
| `dcs_scripts/Disco/DiscoExport.lua` | ✅ Complete | Must be deployed to Saved Games\DCS\Scripts\Disco\. |
| `dcs_scripts/Disco/DiscoArguments.lua` | ⚠️ Stub | All arg numbers are `[???]` placeholders. Empty table at runtime. |
| `dcs_scripts/Export_lua_snippet.lua` | ✅ Complete | Must be appended to Export.lua. |

---

## 8. Test Coverage

114 tests, all passing. Coverage concentrated in:

| Test file | What it covers |
|-----------|----------------|
| `test_mode1_direct_control.cpp` | `DirectControlMode` + `DiscoCommandTable` integration |
| `test_mode2_sequences.cpp` | `SequenceRunner` execution logic |
| `test_mode7_checklists.cpp` | `ChecklistManager` challenge/response flow |
| `test_information_mode.cpp` | `InformationMode` query responses |
| `test_checklist_definition.cpp` | JSON loading of checklist files |
| `test_checklist_library.cpp` | Directory scan and loading |
| `test_checklist_manager.cpp` | State machine and acknowledgment matching |
| `test_aircraft_module.cpp` | `F4EModule` control validation |
| `test_pattern_matcher.cpp` | Legacy pattern matching |
| `test_naming_alignment.cpp` | Verifies intent file `control` names match `F4EModule` control names and `DiscoCommandTable` action names |
| `test_mode_system.cpp` | `ModeController` registration and routing |
| `test_thread_safe_queue.cpp` | Queue concurrency |
| `test_ui_event_queue.cpp` | UI event queue |

**Gap:** No tests for `IntentPipeline` end-to-end (ASR text → action). No tests for `DiscoExportInterface` (requires live UDP socket). No integration test verifying `LoadAircraftIntents()` is called on connect.

---

## 9. Prioritized Fix List

### Critical (system non-functional without these)

**Fix 1: Wire `LoadAircraftIntents()` on DCS Connect**  
In `Application::InitializeIntentPipeline()`, after wiring the speech callback, register a handler on the `UIEventQueue` or use an event bus subscription so that when `DCS_CONNECTION_CHANGE` fires with a non-empty aircraft name, `intentPipeline_->LoadAircraftIntents(aircraft)` is called.  
Alternatively, for immediate functionality: call `intentPipeline_->LoadAircraftIntents("F-4E-45MC")` unconditionally at the end of `InitializeIntentPipeline()`.  
**Files:** `src/core/application.cpp`

**Fix 2: Deploy DCS Lua scripts**  
Verify that `DiscoExport.lua` and `DiscoArguments.lua` are in `%USERPROFILE%\Saved Games\DCS\Scripts\Disco\` and the `Export_lua_snippet.lua` content is in `Export.lua`. Check `dcs.log` for `[DISCO]` entries.

**Fix 3: Fix SequenceDefinition JSON schema mismatch**  
`cold_start_f4e.json` and `f4e_rig_for_landing.json` use `"type"/"id"` step format. Either:
- Update `SequenceDefinition::LoadFromFile()` to also read `"id"` as `controlId` when `"type" == "bios"`, and `"text"` as `speak` when `"type" == "tts"`.
- OR rewrite the JSON files to use the schema the loader expects (`controlId`, `speak`, `preDelayMs`, `postDelayMs`).  
**Files:** `src/sequencing/SequenceDefinition.cpp` and/or the JSON files.

### High Priority

**Fix 4: Load f4e_queries.json**  
`IntentPipeline::LoadAircraftIntents()` should load both `f4e_intents.json` and `f4e_queries.json` (or merge them into one file). Currently the 5 `QueryState` intents are unreachable.  
**Files:** `src/conversation/IntentPipeline.cpp`

**Fix 5: Fix config.json DCS port keys**  
Add `"export_port": 7779` and `"command_port": 7780` under the `"dcs"` key so configuration is explicit and not relying on fallback defaults.  
**File:** `data/config/config.json`

### Medium Priority

**Fix 6: Discover and fill in DiscoArguments.lua argument numbers**  
Use the Witchcraft procedure described in `DiscoArguments.lua` to find real F-4E RWR argument numbers. This enables live cockpit state monitoring and argument callbacks.  
**File:** `dcs_scripts/Disco/DiscoArguments.lua`

**Fix 7: Implement RWR argument registration**  
Uncomment and complete the `RegisterArgument()` block in `Application::InitializeExportInterface()` once argument numbers are known.  
**File:** `src/core/application.cpp`

**Fix 8: Wire DiscoSoundPanel to VoiceManager**  
Sound tab device selection and volume controls have no backend.  
**Files:** `src/ui/DiscoSoundPanel.cpp`, `src/audio/voice_manager.h`

### Low Priority / Tech Debt

**Fix 9: Remove or isolate legacy ConversationSubsystem**  
`ConversationSubsystem`, `PatternMatcher`, `IntentResolver`, `ConversationManager`, `PatternLoader` are initialized but their output is unused. They consume startup time and memory. Either wire them as a fallback or remove them.

**Fix 10: Remove DCSManager dead code**  
`DCSManager` (dcs_manager.h/cpp) is compiled but never instantiated. Consider removing from the build or marking clearly as archived.

**Fix 11: Implement SequenceCondition evaluation (Phase 6)**  
Replace the `(void)step.condition;` stub with actual `GetArgumentValue()` comparison logic.

**Fix 12: Add PTT keybind**  
`config.json` declares `activation_mode: ptt` but there is no implementation. Add a configurable keybind or hotkey that calls `DiscoASR::FlushUtterance()`.
