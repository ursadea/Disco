# Disco Flight Assistant — Code Status Report

**Generated:** 2026-03-22  
**Branch:** 3-22  
**Scope:** Full codebase analysis against DISCO_FUNCTIONAL_REQUIREMENTS.md v1.0

---

## Executive Summary

The Disco codebase has a solid, well-architected foundation. The infrastructure layers — voice engine, DCS communication, sequencing, and UI — are largely complete and production-quality. Significant gaps remain in higher-level feature modes (Modes 3–8) and in the breadth of intent coverage for both aircraft. The core Mode 1 (Direct Pilot Control) pipeline is the most mature end-to-end path. Modes 2 and 7 are substantially built but have data completeness and integration gaps. Modes 4, 5, 6, and 8 have no backend implementation beyond UI placeholders.

---

## 1. Voice Engine — ASR

**Files:** `voice_engine/src/disco_asr.cpp`, `voice_engine/include/voice_engine/disco_asr.h`

### Implemented

The ASR engine is fully implemented and production-ready. It uses the Sherpa-ONNX C API with a Silero VAD v4 front-end feeding a Zipformer offline transducer recognizer. Audio is consumed in 512-sample VAD windows sourced from a miniaudio capture callback. Detected speech segments are placed onto a queue and decoded on a dedicated worker thread. Output text is normalized to lowercase and trimmed. Thread safety is correctly handled via a queue mutex and condition variable, with a separate session mutex that prevents decoder access during shutdown. Latency is measured and logged per utterance (audio duration vs. decode time in milliseconds). Push-to-talk flush is supported via `FlushUtterance()`. The `DiscoAsrConfig` struct exposes all meaningful VAD tuning knobs (threshold, silence duration, speech duration, max duration, window size) and ASR tuning knobs (threads, decoding method).

### Issues

- ASR confidence is hardcoded to `1.0f` in the VoiceManager ASR callback. The Zipformer offline recognizer does not expose a per-utterance confidence score, so this is a known architectural limitation. The downstream pipeline (IntentPipeline, ConversationManager) accepts a confidence parameter and applies gating thresholds against it — but without a real signal, those gates are inert.
- The voice engine README still refers to the project as "Lean Jester Voice Engine (JVE)" — a stale name from a prior iteration. This is documentation drift, not a functional defect.
- ASR model files (Zipformer encoder/decoder/joiner, tokens.txt, Silero VAD) are not committed to the repository. The `data/models/` directory contains only a `.gitignore` and `README.md`. No automated download mechanism exists in the build. The system cannot run without manually acquiring and placing these files.

---

## 2. Voice Engine — TTS

**Files:** `voice_engine/src/disco_tts.cpp`, `voice_engine/include/voice_engine/disco_tts.h`

### Implemented

The TTS engine is fully implemented using Sherpa-ONNX with Piper VITS models. `Initialize()` accepts a model directory path and automatically locates the `.onnx` file, `tokens.txt`, and the `espeak-ng-data/` subdirectory. `Synthesize()` returns float32 audio samples with sample rate. `SynthesizeToFile()` correctly encodes 16-bit PCM WAV with a proper RIFF header. Speed scaling is correctly mapped to `length_scale` (reciprocal of speed scale). The engine is thread-safe for concurrent synthesis calls after initialization. The noise scale and noise scale W parameters are set to Piper-recommended defaults.

### Issues

- TTS model files (Piper joe-medium VITS) are not committed to the repository. Same constraint as ASR — must be manually acquired.
- No emotion modulation or prosody variation is implemented. The requirements specify "emotion modulation (calm, tense, urgent)" and "natural prosody." Piper VITS models are single-style; achieving this would require multiple models or a different synthesis approach. No design for this exists.
- No voice profile selection mechanism exists. The requirements call for "configurable voice profiles." The speaker ID and speed scale are set at initialization time only.

---

## 3. Voice Pipeline Integration

**Files:** `src/audio/voice_manager.cpp`, `src/audio/voice_manager.h`

### Implemented

`VoiceManager` correctly orchestrates the full audio pipeline: miniaudio capture → InputThread → thread-safe audio queue → ProcessingThread → DiscoASR → ASR callback → IntentPipeline (or legacy ConversationManager) → TTS → audio output. The self-hearing feedback loop is prevented by suppressing audio queue ingestion via `is_speaking_` during TTS playback. The mic device index is configurable. Audio is accumulated into 1024-sample batches before being fed to the VAD to reduce overhead. TTS synthesis is performed on the calling thread and the resulting float32 samples are passed to AudioOutput for playback.

### Issues

- No push-to-talk mechanism is wired through the UI. `FlushUtterance()` exists on `DiscoASR` but is never called from a PTT event. The system is continuous-listen only.
- The speech routing branch logic in VoiceManager contains two paths: a `speech_callback_` path (used when IntentPipeline is active) and a direct `conversation_manager_.ProcessSpeech()` fallback. Only one fires per session, but the coexistence of two routing paths is a maintenance risk.

---

## 4. Mode 1 — Direct Pilot Control

### Implemented

The full pipeline for Mode 1 is the most complete operating mode in the project.

**Intent Resolution — PhraseResolver** (`src/conversation/PhraseResolver.cpp`)

`PhraseResolver` loads intent JSON files and resolves transcript text against registered phrases. Scoring uses exact match (1.0), substring containment (0.95 / 0.90), and word-level Jaccard similarity with a minimum threshold of 0.6. Thread-safe via a mutex on the entries vector.

**Intent Data — F-4E** (`data/intents/f4e_intents.json`)

Covers gear up/down, flaps up/half/full, speed brakes in/out, master arm on/safe, hook up/down, nav lights on/off. Each intent has 4–6 phrase variants. Also includes entries for the rig-for-landing sequence trigger and the engine start checklist trigger.

**Intent Data — F-14** (`data/intents/f14_intents.json`)

Covers gear, flaps, hook, speed brakes, master arm, and wing sweep (auto/forward/aft). Includes a rig-for-landing sequence trigger and carrier landing checklist trigger.

**IntentPipeline** (`src/conversation/IntentPipeline.cpp`)

The central dispatch hub. Receives transcripts from VoiceManager, gives active checklists first refusal, resolves intent via PhraseResolver, and dispatches to DirectControl, RunSequence, StartChecklist, AbortChecklist, QueryState, and Unknown handlers. Aircraft intent files are loaded on DCS connection based on the aircraft type string.

**DirectControlMode** (`src/modes/direct_control_mode.cpp`)

Validates the resolved control/position pair through the aircraft module, looks up the action in `DiscoCommandTable`, and sends one or more `SendClick()` calls to DCS. Multi-step actions include a 50ms inter-click delay. Response generation produces varied confirmation prefixes (Roger, Wilco, Copy, Check) with control-aware phrasing for gear, flaps, master arm, hook, and speed brakes.

**Command Table** (`data/F4E_CommandTable.json`)

Contains verified device IDs and command IDs for: gear (dev20), hook (dev20), anti-skid (dev20), speed brakes (dev25), flaps (dev25), master arm (dev27), full pilot RWR panel (dev67), WSO RWR subset (dev67), and exterior lights (dev69). All entries are annotated with DCS argument references and panel label notes.

**DCS Interface** (`src/dcs/DiscoExportInterface.cpp`)

Complete UDP bridge on port 7779 (receive) and 7780 (send). Parses JSON ownship telemetry (IAS, TAS, Mach, altitude, vertical speed, heading, AoA, G-forces, fuel, RPM, aircraft type) and cockpit argument deltas. Sends `CLICK deviceId cmdId value` commands. Heartbeat timeout triggers disconnection. Connection callback fires on state changes, enabling automatic per-aircraft intent loading.

**Lua Export Plugin** (`dcs_scripts/Disco/DiscoExport.lua`)

Fully implemented DCS-side plugin. Opens bidirectional UDP sockets, exports JSON telemetry at 20 Hz, processes inbound CLICK commands via `performClickableAction()`, and supports ARGS_RELOAD and DEBUG_DUMP utility commands.

**F-4E Aircraft Module** (`src/aircraft/f4e_module.cpp`)

Defines the control set (gear, flaps, master arm, hook, speed brake, canopy, lights), weapon definitions (AIM-7, AIM-9, AGM-65, Mk-82, CBU-52, M61 Vulcan), sequence references, and checklist references. `ValidateControl()` checks control existence and valid position values.

### Partially Implemented

**Phrase coverage gaps vs. requirements:** The requirements list Mode 1 commands including "Radar to standby," "Arm Sparrow," "Select Sidewinders," "Set ripple quantity 4," "Set interval 50 milliseconds," "Maverick power on," "Maverick uncage," and similar weapons/radar commands. None of these appear in the F-4E intent file. The command table also lacks radar mode entries, weapon selector entries, and armament panel entries for ripple quantity and interval.

**F-14 C++ module absent:** The F-14 intent file exists but there is no `F14Module` C++ class. `AircraftFactory::Create()` only instantiates `F4EModule` — the F-14 branch is commented out. Without a module, `DirectControlMode` cannot execute F-14 commands because `ValidateControl()` has no implementation for that aircraft.

**Natural language flexibility:** Each intent has 4–6 phrase variants. The current `PhraseResolver` uses word-Jaccard similarity scoring — not a semantic intent recognizer. It will miss paraphrases that do not share keywords, and has no phonetic fuzzy matching for common ASR mis-recognitions. The requirements specify "intent recognition, not rigid phrase matching."

**Legacy ConversationManager path:** A second intent routing path exists via `ConversationSubsystem` → `ConversationManager` → `IntentResolver` → `PatternMatcher` (regex-based). It is wired up in Application but superseded by IntentPipeline for DCS use. Both paths coexist. The legacy path is not exercised in normal operation but is not removed either.

### Not Implemented

- Configurable confirmation mode (prompting before execution) is not implemented. The requirements note this as a configurable option.
- No visual panel state verification after command execution.

---

## 5. Mode 2 — Pilot Semi-Automation

### Implemented

**SequenceRunner** (`src/sequencing/SequenceRunner.cpp`)

A fully implemented background-thread executor. Supports Start, Pause, Resume, and Abort with correct atomic state and condition variable synchronization. Steps are executed in order with configurable pre- and post-delays. DCS clicks are dispatched through `DiscoExportInterface` and `DiscoCommandTable`. TTS narration is spoken per-step when a `speak` field is provided.

**SequenceDefinition** (`src/sequencing/SequenceDefinition.cpp`)

Loads sequence definitions from JSON. The schema supports control/value/speak/delay fields per step.

**Data — Sequences**

- `data/sequences/f4e_rig_for_landing.json`: flaps down, hook down, master arm safe, radar standby, exterior lights on. Aligns with the requirements example for that trigger.
- `data/sequences/cold_start_f4e.json`: battery, inverter, fuel pumps, right engine start, generators, left engine start.

### Partially Implemented

**Schema mismatch in cold start file:** `cold_start_f4e.json` uses a `type`/`text`/`id`/`value` schema (distinguishing `bios` and `tts` step types) while `SequenceDefinition::LoadFromFile()` expects a `control`/`value`/`speak` schema. These are incompatible. The cold start sequence would fail to execute correctly at runtime.

**Incomplete sequence coverage:** The requirements list "Configure for bomb run," "Set up for air-to-air," "Hot pit ready," "Fence in," and "Fence out" as Mode 2 examples. None have corresponding JSON files. The F-4E module's `InitializeSequences()` references files for A2A setup, A2G setup, hot start, and engine shutdown — none of these exist in `data/sequences/`.

**F-14 sequences missing:** The F-14 intent file references `f14_rig_for_landing` but no such file exists in `data/sequences/`.

**No voice-triggered pause/resume:** The requirements imply the ability to interrupt or pause a sequence. Abort is implemented; pause/resume are implemented in the runner but are not exposed through any intent phrase.

**No intent confirmation before execution:** The requirements imply sequences should confirm intent before running. No confirmation step is implemented.

---

## 6. Mode 3 — Information Mode (Experimental)

### Implemented

**InformationMode** (`src/modes/information_mode.cpp`)

Implemented and wired into `IntentPipeline`. Handles: fuel (internal + external in pounds, with low fuel warning), speed (IAS in knots + Mach), altitude (MSL in feet + AGL), heading (magnetic in degrees), vertical speed, G-force, engine RPM state, aircraft type, and composite status. All handlers pull live data from `DiscoExportInterface::GetCurrentState()`. Unit conversions are implemented (m/s → knots, m → ft, rad → degrees, kg → lbs).

**Query Intents** (`data/intents/f4e_queries.json`)

Covers fuel, speed, altitude, heading, and status queries with multiple natural-language phrases each.

### Partially Implemented

**Query file not loaded by default:** `IntentPipeline::LoadAircraftIntents()` loads `data/intents/f4e_intents.json` but does not also load `data/intents/f4e_queries.json`. The query intents are in a separate file that is never read, so all information queries would fail to resolve at runtime.

**Missing query types from requirements:** "Distance to target," "Radar contact bearing," and "Wind over deck" are listed in the requirements as Mode 3 examples. These are not implemented. The requirements correctly anticipate this may be unavailable and call for an honest fallback, but the current fallback text ("I don't understand that query") is generic rather than informative.

**No F-14 query file exists.**

---

## 7. Mode 4 — Educational Mode

### Not Implemented

Mode 4 (step-by-step instructional guidance with pause-and-acknowledge flow) has no backend implementation. The `Intent::Type::TRAINING` enum value and a `TrainingIntent` struct are defined in `src/conversation/intent.h`, and the mode checkbox exists in `DiscoModePanel`, but no handler exists in `IntentPipeline` for training intents, no educational content data files are present under `data/`, and toggling the UI checkbox has no effect on behavior.

---

## 8. Mode 5 — Direct WSO/RIO Control

### Partially Implemented

The F-4E command table includes WSO RWR entries (`WSO_RWR_HANDOFF`, `WSO_RWR_POWER_ON/OFF`, `WSO_RWR_LOW_ALT`, `WSO_RWR_TGT_SEP`, `WSO_RWR_SYS_TEST`, dev67). The `DiscoModePanel` has a WSO checkbox.

However, there is no intent routing distinction between pilot commands and WSO commands. All resolved intents flow through the same `DirectControlMode` handler regardless of crew position. No WSO-specific intent file exists. No `WSO_*` intents are defined anywhere in the current intent files. There is no concept of a "crew member address" in the architecture — the system cannot distinguish "Jester, do X" from "set X" at the intent level. The requirements list specific WSO commands (tune TACAN, set flare program, radar to pulse-doppler, switch to Phoenix) that have no coverage.

---

## 9. Mode 6 — WSO/RIO Task Automation

### Not Implemented

Mode 6 (autonomous multi-step WSO/RIO task execution with confirmation, progress reporting, and weapon release confirmation) has no implementation. The UI checkbox exists. There are no sequence files for WSO tasks, no intent patterns, and no handler in `IntentPipeline`. The requirements specify intent confirmation before execution, step-by-step progress reporting, and explicit weapon release confirmation — none of these WSO-specific behaviors exist anywhere in the codebase.

---

## 10. Mode 7 — Interactive Checklists

### Implemented

**ChecklistManager** (`src/sequencing/ChecklistManager.cpp`)

A complete, well-engineered state machine. Reads a `ChecklistDefinition`, speaks a preamble, then reads each challenge item and waits for an acknowledgment response. Acknowledgment matching supports exact response text plus a set of generic aviation words (roger, check, set, done, confirmed, wilco, affirmative, good, copy). Abort via "abort" or "stop checklist" is handled. States are Idle, WaitingResponse, Aborted, Completed. Thread safety is correct with a mutex and atomic state. Timing delays are managed on detached threads so the calling thread is not blocked.

**ChecklistDefinition / ChecklistLibrary** (`src/sequencing/ChecklistDefinition.cpp`, `ChecklistLibrary.cpp`)

Both are implemented. `ChecklistDefinition` loads from JSON. `ChecklistLibrary` holds a collection of definitions and provides lookup by ID string.

**Data** (`data/checklists/f4e_engine_start.json`)

Complete and matches the requirements checklist exactly: battery, fuel pumps, throttles idle, left engine start, monitor RPM, right engine start, generators. Additional files `landing_checklist_f4e.json` and `F-4E_CheckLists.json` also exist.

**Intent Trigger**

The F-4E intent file includes the engine start checklist trigger. The F-14 intent file includes a carrier landing checklist trigger.

### Partially Implemented

**F-14 carrier landing checklist missing:** Referenced in the F-14 intent file by resource ID `f14_carrier_landing` but no corresponding JSON file exists in `data/checklists/`.

**F-4E checklist completeness:** The F-4E module's `InitializeChecklists()` references eight checklist files (pre-flight, before engine start, after engine start, before takeoff, before landing, after landing, engine fire, and a normal landing). Only two to three JSON files exist in `data/checklists/`. Five or six referenced files are absent.

**Advance trigger phrases:** The requirements specify "continue on 'next,' 'go on,' 'got it.'" `ChecklistManager` does not handle these phrases as advance triggers. Only the specific expected response word and generic acknowledgment words trigger advancement. Informational-step auto-advance works, but the user cannot say "next" to progress.

**ChecklistLibrary startup loading:** `IntentPipeline::HandleStartChecklist()` looks up checklists in `ChecklistLibrary` by resource ID, but there is no visible code path in `Application::InitializeSubsystems()` that pre-loads all checklist JSON files into the library. The library would be empty at runtime, causing all checklist start requests to fail silently with "I don't have that checklist."

---

## 11. Mode 8 — Banter Mode

### Not Implemented

Mode 8 (context-aware immersion banter) has no backend implementation. The UI has a banter checkbox and intensity slider, and `DiscoUIState` tracks `banter_enabled` and `banter_volume`. No banter content data files exist anywhere in `data/`. No part of the pipeline generates spontaneous commentary, reads banter_enabled, or triggers any contextual banter response. The entire feature is UI scaffolding only.

---

## 12. Aircraft Modularity

### Implemented

The architecture for aircraft modularity is sound. `AircraftModule` is a clean base class. `AircraftFactory` creates modules by type string. `F4EModule` is fully defined with controls, weapons, sequence references, and checklist references. Per-aircraft intent files and command tables follow a consistent naming convention. `IntentPipeline` auto-loads the correct intent file on DCS connection.

### Issues

**F-14 C++ module is absent.** The F-14 intent and checklist intent files exist but the `F14Module` C++ class does not. `AircraftFactory::Create()` returns `nullptr` for F-14 type strings. `DirectControlMode` cannot execute F-14 commands because there is no module to call `ValidateControl()` on. The F-14 command table has also never been created.

**Only one aircraft is runtime-functional.** Despite the modular architecture, only the F-4E can actually execute commands end-to-end. All F-14 data is orphaned.

---

## 13. DCS Communication Layer

### Implemented

`DiscoExportInterface` is production-quality: complete UDP bridge with heartbeat detection, thread-safe state access with mutex-guarded reads, argument monitoring with delta filtering, connection callbacks, and both receive and send socket management.

`DiscoCommandTable` loads the F-4E command table from JSON and provides O(1) lookup by action name.

`DiscoExport.lua` correctly implements the DCS-side export, telemetry packaging at 20 Hz, click command processing, and utility commands (ARGS_RELOAD, DEBUG_DUMP, PING).

### Issues

**DiscoArguments.lua contains only placeholder values.** The argument monitoring table currently has placeholder argument numbers (999) for all F-4E RWR indicator lights. These must be replaced with real argument numbers discovered via the Witchcraft tool or DEBUG_DUMP. Until replaced, no cockpit argument callbacks will fire.

**Schema mismatch in cold_start_f4e.json.** This sequence file uses `type`/`id`/`value` (BIOS-style) instead of the `control`/`value`/`speak` schema that `SequenceDefinition::LoadFromFile()` expects. Loading this file will silently produce an empty or malformed sequence.

**Two DCS communication layers coexist.** `DCSManager` + `DCSConnection` (DCS-BIOS binary protocol, port 5010) and `DiscoExportInterface` (custom JSON/UDP, port 7779) are both present. `DCSManager` is initialized in `Application::InitializeSubsystems()` alongside `DiscoExportInterface`. Only `DiscoExportInterface` is used for actual command execution. `DCSManager` represents architectural debt from a prior integration design.

---

## 14. UI Layer

### Implemented

The wxWidgets UI is structurally complete for the current scope. Components include: `MainFrame` with tabbed panels, `MonitorPanel` (transcript, ASR confidence, listening indicator, DCS connection status, sequence badge), `DiscoModePanel` (all 8 mode checkboxes, banter intensity slider), `DiscoConnectionPanel` (DCS host/port, connect/disconnect), `DiscoDebugPanel` (outbound command log), `DiscoSoundPanel` (audio device selection), `ConfigPanel` (voice and banter settings), and `ChecklistPanel` (checklist state display).

UI events are routed thread-safely: non-urgent updates via `UIEventQueue` polled on a 33ms timer, urgent updates (transcript, checklist state change) via direct `wxPostEvent()`. The architecture correctly isolates backend threads from the UI thread.

---

## 15. AI Crew Monitor

### Partially Implemented

`AICrewMonitor` (`src/ai_monitor/ai_crew_monitor.cpp`) is implemented with a monitoring worker thread and activity level classification (Idle, Routine, Tactical, Emergency). Configuration for `respect_ai_priority`, `defer_on_emergency`, and `defer_on_combat` is loaded. `CanExecuteCommand()` blocks commands appropriately during emergency or tactical states.

However, `AICrewMonitor` is not wired into `Application::InitializeSubsystems()` and is not connected to `IntentPipeline`. No DCS state data populates the activity level — the monitor runs but is always in the Idle state and never consulted before command dispatch.

---

## 16. Testing Coverage

A test suite using Google Test v1.14.0 exists across `tests/unit/` and `tests/integration/`:

- Pattern matcher, aircraft module (control validation), checklist definition, checklist library, checklist manager state machine, mode system routing, sequence definition, thread-safe queue, UI event queue, naming alignment.
- Integration tests for Mode 1 direct control, Mode 2 sequences, Mode 7 checklists, and information mode.

The test suite covers the core data structures and state machines well. Notable gaps: no tests for DiscoASR, DiscoTTS, VoiceManager, PhraseResolver, IntentPipeline dispatch, DiscoExportInterface, or any F-14 coverage. The Modes 4, 5, 6, and 8 have no tests because they have no implementation.

---

## 17. Summary Table

| Requirement | Status | Key Gap |
|---|---|---|
| Mode 1 — Direct Control (F-4E) | Mostly complete | Radar, weapons, TACAN intents absent |
| Mode 1 — Direct Control (F-14) | Intent file only | No F14Module C++ class; no command table |
| Mode 2 — Semi-Automation | Core runner complete | Schema mismatch in cold start; 4+ sequence files missing |
| Mode 3 — Information Mode | Implemented | Query file never loaded; 3 query types missing |
| Mode 4 — Educational Mode | Not implemented | UI checkbox only |
| Mode 5 — Direct WSO Control | Command table entries exist | No routing, no intent file, no crew addressing |
| Mode 6 — WSO Task Automation | Not implemented | UI checkbox only |
| Mode 7 — Interactive Checklists | Engine start complete | ChecklistLibrary not loaded at startup; 5+ checklist files missing; "next/go on" not handled |
| Mode 8 — Banter Mode | Not implemented | UI controls only; no content data |
| ASR Engine | Fully implemented | Models not bundled; confidence always 1.0 |
| TTS Engine | Fully implemented | Models not bundled; no emotion/prosody variation |
| DCS Communication | Fully implemented | Argument table has placeholders; two competing layers |
| F-4E Aircraft Module | Complete for defined controls | Weapons/radar/TACAN controls not in intent data |
| F-14 Aircraft Module | Not implemented | No C++ class; orphaned JSON data |
| Natural Language Flexibility | Phrase matching only | Not semantic intent recognition |
| Immersion / Varied Responses | Basic prefix variation | No personality, no context-aware banter |

---

*End of report.*
