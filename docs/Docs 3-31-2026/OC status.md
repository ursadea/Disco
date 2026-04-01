# Disco Flight Assistant — Project Status Report

**Date:** March 31, 2026  
**Based on:** DISCO_FUNCTIONAL_REQUIREMENTS.md v1.0 (2026-02-15)  
**Reference Control Data:** f-4e_commands.csv, f-4e_commands.json, f-4e_disco_controls.json

---

## Executive Summary

Disco is a mature, well-architected project with a solid foundation. The core infrastructure (DCS integration, voice pipeline, intent recognition, audio subsystem, UI framework, test harness) is largely complete and functional. The F-4E Phantom II aircraft module is the primary focus and has the most coverage, but even there, significant gaps remain between the available cockpit controls (484 unique controls in the reference data) and what Disco currently supports (10 controls in the F4E module, 44 actions in the command table).

Four of the eight operational modes are not implemented at all. The F-14 Tomcat has intent data but no C++ module. The system is production-ready for basic direct control and information queries on a limited set of F-4E controls, but far from the full vision described in the requirements.

---

## 1. Core Operating Modes

### Mode 1 — Direct Pilot Control: COMPLETE (with limited scope)

**Implementation Details:**
- `DirectControlMode` class (`src/modes/direct_control_mode.cpp`) handles intent-to-command routing
- Validates controls against the aircraft module before sending to DCS
- Looks up action names in `DiscoCommandTable` which loads `data/F4E_CommandTable.json`
- Sends commands via `DiscoExportInterface` using the CLICK wire protocol (`"CLICK <deviceId> <cmdId> <value>\n"`)
- Supports multi-click sequences with 50ms inter-click delays for guarded switches
- Randomized confirmation responses (Roger, Wilco, Copy, Check) with control-specific messages
- Parameter extraction supports position, action, and state keys with normalization

**Supported Controls (10 in F4EModule):**
| Control | DCS-BIOS ID | Positions | Command Table Actions |
|---------|-------------|-----------|----------------------|
| Gear | GEAR_LEVER | UP, DOWN | GEAR_UP, GEAR_DOWN |
| Flaps | FLAP_SWITCH | UP, HALF, FULL | FLAPS_UP, FLAPS_HALF, FLAPS_FULL + aliases |
| Master Arm | MASTER_ARM_SW | SAFE, ARM | MASTER_ARM_ARM, MASTER_ARM_SAFE |
| Hook | HOOK_LEVER | UP, DOWN | HOOK_UP, HOOK_DOWN |
| Speed Brake | SPEED_BRAKE_SWITCH | IN, OUT, HOLD | SPEED_BRAKE_OUT, SPEED_BRAKE_IN, SPEED_BRAKE_STOP, SPEED_BRAKE_HOLD |
| Canopy | CANOPY_HANDLE | OPEN, CLOSE | CANOPY_OPEN, CANOPY_CLOSE |
| Landing Lights | LANDING_LIGHT_SW | OFF, ON | LANDING_LIGHT_ON, LANDING_LIGHT_OFF |
| Nav Lights | NAV_LIGHTS_SW | OFF, DIM, BRIGHT | NAV_LIGHTS_DIM, NAV_LIGHTS_BRIGHT, NAV_LIGHTS_OFF |
| Position Lights | POSITION_LIGHTS_SW | OFF, ON | POSITION_LIGHTS_ON, POSITION_LIGHTS_OFF |
| Taxi Lights | TAXI_LIGHT_SW | OFF, ON | TAXI_LIGHT_ON, TAXI_LIGHT_OFF |

**Command Table Coverage (44 actions total):**
The command table also includes RWR controls (pilot + WSO: handoff, priority, search, low alt, tgt sep, sys test, unknown, power on/off) that are NOT exposed through the F4EModule's control registry. This means RWR commands pass validation through the command table but would fail aircraft module validation.

**Gap Analysis:**
- The reference control data (f-4e_disco_controls.json) contains **484 unique controls** across 30+ device systems
- The F4E command table maps **44 actions** (covering ~9% of available controls)
- The F4EModule registers only **10 controls** for validation
- Missing major systems: ICS (intercom), ARC-164 (UHF radio), IFF, Countermeasures (ALE-40), AFCS (autopilot), INS, Navigation Computer, TACAN, HSI, Radar (APQ-120), HUD, Compass, Electrics, Fuel System, Oxygen, Weapons stations (individual arm switches, delivery mode, weapon select, ripple/interval), EO Target Designator, and many more

---

### Mode 2 — Pilot Semi-Automation: COMPLETE

**Implementation Details:**
- `SequenceRunner` (`src/sequencing/SequenceRunner.cpp`) executes multi-step sequences in a background thread
- Supports pause, resume, and abort operations
- Each step can include TTS announcements and DCS-BIOS commands
- Sequences are defined in JSON files under `data/sequences/`
- `SequenceDefinition` models the data structure with step arrays
- The ModeController does not have a dedicated Mode 2 handler; sequences are triggered via `RunSequence` intent type routed through `IntentPipeline`

**Defined Sequences:**
| Sequence | File | Steps |
|----------|------|-------|
| Cold Start | `data/sequences/cold_start_f4e.json` | 13 steps with TTS + BIOS commands |
| Rig for Landing | `data/sequences/f4e_rig_for_landing.json` | 5 steps (flaps, hook, master arm, radar, lights) |

**F4EModule References (6 sequences):**
The F4EModule references 6 sequences (Cold Start, Hot Start, Rig for Landing, Air-to-Air Setup, Air-to-Ground Setup, Engine Shutdown), but only 2 JSON files exist in `data/sequences/`. The following are referenced but missing:
- `data/sequences/f4e_hot_start.json`
- `data/sequences/f4e_a2a_setup.json`
- `data/sequences/f4e_a2g_setup.json`
- `data/sequences/f4e_shutdown.json`

**Intent Coverage:**
- `f4e_intents.json` has 1 `RunSequence` intent: "rig_for_landing" with 6 phrase variants

---

### Mode 3 — Information Mode: COMPLETE

**Implementation Details:**
- `InformationMode` class (`src/modes/information_mode.cpp`) with 9 query handlers
- Reads live telemetry from `DiscoExportInterface::GetCurrentState()` via `OwnshipState`
- Unit conversions: meters-to-feet, m/s-to-knots, radians-to-degrees, kg-to-pounds
- Context-aware responses (e.g., fuel low warnings, high G cautions, radar altitude shown only below 5000 ft)

**Supported Queries (9):**
| Query | Keywords | Data Source |
|-------|----------|-------------|
| Fuel | fuel, gas | fuel_int_kg, fuel_ext_kg |
| Speed | speed, airspeed, velocity | ias_ms, mach |
| Altitude | altitude, alt, angels | alt_msl, alt_agl |
| Heading | heading, course | hdg_rad |
| Vertical Speed | vertical, climb | vs_ms |
| G-Force | g, gforce | gz |
| Engines | engines, engine | rpm_left, rpm_right |
| Aircraft | aircraft | aircraftType |
| Status | status | Combined (alt, speed, heading, fuel) |

**Intent Coverage:**
- `f4e_queries.json` has 5 QueryState intents (fuel, speed, altitude, heading, status)
- Missing intent definitions for: vertical speed, G-force, engines, aircraft (though handlers exist)

---

### Mode 4 — Educational Mode: NOT IMPLEMENTED

No code exists for step-by-step instructional guidance. The requirements specify:
- Structured steps with pause after each
- Continue on "next", "go on", "got it"
- Examples: "How do I fire a Maverick?", "Walk me through carrier landing"

**What exists:** The `F-4E_CheckLists.json` master checklist (1693 lines) contains extensive procedural content that could serve as educational material, but there is no educational mode handler to present it with step-by-step pacing.

---

### Mode 5 — Direct WSO/RIO Control: NOT IMPLEMENTED

No dedicated WSO/RIO control mode exists. The requirements specify voice manipulation of backseat systems:
- "Set flare program one"
- "Radar to pulse-doppler"
- "Tune TACAN 71X"
- "Set radar range 100 miles"
- "Switch to Phoenix"

**What exists:** The F4EModule's `SupportsFeature()` method declares support for "radar", "rwr", "ecm", "maverick", "sparrow", "sidewinder", but no WSO-specific control paths, intents, or command table entries exist. The reference control data contains extensive WSO controls (WSO intercom, RIO UHF, WSO radar controls, WSO ALE-40, WSO stick, WSO canopy, etc.) that are completely unmapped.

---

### Mode 6 — WSO/RIO Task Automation: NOT IMPLEMENTED

No autonomous multi-step task execution for WSO tasks. Requirements specify:
- "Lock that bandit"
- "Engage target with Sparrow"
- "Hit that house with a Maverick"
- "Designate ground target"
- Must confirm intent, execute sequence, report progress, confirm weapon release

**What exists:** The SequenceRunner infrastructure could theoretically support this, but no WSO task sequences are defined. The `F-4E_CheckLists.json` contains weapon launch checklists (AIM-7/9 Launch, M61A1, AGM-65, etc.) but these are checklist items, not automated sequences.

---

### Mode 7 — Interactive Checklists: COMPLETE

**Implementation Details:**
- `ChecklistManager` (`src/sequencing/ChecklistManager.cpp`) implements challenge-response flow
- Speaks challenge item via TTS, waits for verbal acknowledgment
- Fuzzy matching for acknowledgment responses
- Auto-advances on narrative items (empty expected response)
- Supports abort mid-checklist
- `ChecklistLibrary` loads all JSON checklist files from directory
- `ChecklistDefinition` models challenge/response items with preamble

**Defined Checklists:**
| Checklist | File | Status |
|-----------|------|--------|
| Engine Start | `data/checklists/f4e_engine_start.json` | 7 items, complete |
| Landing | `data/checklists/landing_checklist_f4e.json` | 4 items, complete |
| Master Checklist | `data/checklists/F-4E_CheckLists.json` | 15+ sections, extremely comprehensive |

**F4EModule References (8 checklists):**
The F4EModule references 8 checklists, but only 3 JSON files exist. Missing:
- `data/checklists/f4e_preflight.json`
- `data/checklists/f4e_before_start.json`
- `data/checklists/f4e_after_start.json`
- `data/checklists/f4e_before_takeoff.json`
- `data/checklists/f4e_before_landing.json`
- `data/checklists/f4e_after_landing.json`
- `data/checklists/f4e_engine_fire.json`

**Intent Coverage:**
- `f4e_intents.json` has 15 `StartChecklist` intents covering: engine start, master checklist, landing, takeoff, shutdown, after landing, before start, after start, fence in, fence out, carrier landing, air refueling
- 1 `AbortChecklist` intent with 4 phrase variants

---

### Mode 8 — Banter Mode (Overlay): NOT IMPLEMENTED

No context-aware immersive banter system exists. Requirements specify:
- Context-aware, mission-relevant, semi-humorous, non-intrusive
- Examples: "That was a close one.", "We're painting him good."

**What exists:** The `F-4E_CheckLists.json` contains a "Jester Context Actions" section with some contextual phrases, but no banter engine, phrase pool, or context detection system is implemented.

---

## 2. Aircraft-Specific Functional Scope

### F-4E Phantom II

#### Weapons Support

| Weapon | In F4EModule | In Command Table | In Intents | In Checklists | Status |
|--------|-------------|-----------------|------------|---------------|--------|
| AIM-7 Sparrow | Yes (catalog) | No | No | Yes (AIM-7 Launch checklist) | Partial |
| AIM-9 Sidewinder | Yes (catalog) | No | No | Yes (AIM-9 Launch checklist) | Partial |
| AGM-65 Maverick | Yes (catalog) | No | No | Yes (AGM-65 checklist) | Partial |
| Mk-82/83/84 bombs | Mk-82 in catalog | No | No | Yes (Bomb Delivery checklist) | Partial |
| CBU cluster munitions | CBU-52 in catalog | No | No | Yes | Partial |
| M61A1 Gun | Yes (catalog) | No | No | Yes (M61A1 checklist) | Partial |
| AGM-12 Bullpup | Yes (catalog) | No | No | Yes | Partial |
| SUU-23 Gun Pod | No | No | No | Yes | Partial |
| Mk-series bombs | No | No | No | Yes | Partial |
| Rockets | No | No | No | Yes | Partial |
| AGM-45 Shrike | No | No | No | Yes | Partial |

**Key Gap:** Weapons are defined in the F4EModule catalog (names, types, aliases, quantities) but there are NO command table entries for weapon selection, arming, or firing. The command table only covers basic flight controls, lights, and RWR. None of the example direct commands from the requirements work:
- "Arm Sparrow" — NO command table entry
- "Select Sidewinders" — NO command table entry
- "Set ripple quantity 4" — NO command table entry
- "Set interval 50 milliseconds" — NO command table entry
- "Gun selected" — NO command table entry
- "Maverick power on" — NO command table entry
- "Maverick uncage" — NO command table entry

#### F-4E Checklists

**Engine Start Checklist:** COMPLETE
- JSON file exists with 7 items (Battery ON, Fuel pumps ON, Throttles IDLE, Engine start LEFT, Monitor RPM, Engine start RIGHT, Generators ON)
- Matches requirements exactly

**Landing Checklist:** COMPLETE
- JSON file exists with 4 items (Gear DOWN, Flaps DOWN, Speed brake AS REQUIRED, Master Arm SAFE)
- Requirements specify 6 items (adds Hook AS REQUIRED, Fuel CHECK) — the JSON version is a simplified subset

**Master Checklist:** COMPLETE (extensive)
- `F-4E_CheckLists.json` (1693 lines) contains 15+ sections covering the full flight envelope
- Sections include: Before Start, Start, After Start, Takeoff, Climb Fence In, Descent Fence Out, Landing, Carrier Landing, After Landing, Shutdown, A-A Refueling, Fence In A-A, AIM-7/9 Launch, M61A1, AGM-12, AGM-65, AGM-45, Bullpup, Rockets, Bomb Delivery, Jester Context Actions

---

### F-14 Tomcat

**Status: PARTIAL — Data Only, No Implementation**

| Component | Status |
|-----------|--------|
| C++ Module | NOT IMPLEMENTED — No `f14_module.h/cpp` |
| Aircraft Factory | Only returns F-4E |
| Command Table | NOT IMPLEMENTED — No F-14 command table |
| Intents | EXISTS — `data/intents/f14_intents.json` with 15 intents |
| Checklists | NOT IMPLEMENTED — No F-14 checklist files |
| Sequences | NOT IMPLEMENTED — No F-14 sequence files |

**F-14 Intent Coverage (15 intents):**
- 13 DirectControl intents (gear, flaps, wing sweep, hook, speed brakes, master arm, etc.)
- 1 RunSequence intent (rig for landing)
- 1 StartChecklist intent (carrier landing checklist)

**Requirements vs Reality:**
The requirements specify extensive F-14 support including AIM-54 Phoenix, LANTIRN, TWS radar, pulse-doppler search, TACAN tuning, bar scan, and semi-automation sequences ("Set up for long-range intercept", "Configure for carrier landing"). None of this is implemented beyond the intent JSON file.

---

## 3. Natural Language Flexibility

### Phrase-Based Resolution: COMPLETE
- `PhraseResolver` loads JSON phrase tables and uses word-level Jaccard similarity matching
- Threshold >= 0.6 for match confidence
- Exact and substring bonuses for better matching
- Supports multiple phrasings per intent (each intent has a phrases array)

### Regex-Based Pattern Matching: COMPLETE
- `PatternMatcher` with priority-ordered regex patterns
- `PatternLoader` loads patterns from JSON files
- `data/patterns/common_patterns.json` — 7 patterns (confirmation, negation, correction, clarification, help, crew status, generic state query)
- `data/patterns/f4e_commands.json` — 24 patterns (gear, flaps, lights, canopy, master arm, speed brake, hook, throttle, eject, engine start/shutdown, checklists, queries, training)

### Intent Types: COMPLETE
- COMMAND, QUERY, TRAINING, CHECKLIST_RESPONSE, MODE_SWITCH, CONFIRMATION, NEGATION, CORRECTION, UNKNOWN
- `IntentPipeline` orchestrates ASR-to-action dispatching
- `IntentResolver` handles pattern-based resolution (has TODO: load patterns from file instead of hardcoded)

### Gap: The requirements emphasize that "each action must support multiple phrasings" with examples like "Rig for bombing", "Configure for bomb attack", "Let's drop some iron", "Time to move some mud" all mapping to the same action. The current phrase coverage is limited to the intents defined in JSON files. Weapon-related actions have zero phrase coverage because they have no intent definitions.

---

## 4. TTS / ASR Design Goals

### TTS: COMPLETE
- Sherpa-ONNX Piper VITS TTS (`vits-piper-en_US-joe-medium`)
- `DiscoTTS` wrapper in `voice_engine/src/disco_tts.cpp`
- Integrated into `VoiceManager` with audio output pipeline
- CMake scripts for automatic model download

### ASR: COMPLETE
- Sherpa-ONNX Zipformer ASR with Silero VAD for voice activity detection
- `DiscoASR` wrapper in `voice_engine/src/disco_asr.cpp`
- Continuous listening with VAD-triggered processing
- Audio pipeline: Microphone → InputThread → audio_queue → ProcessingThread → ASR → SpeechCallback → IntentPipeline
- CMake scripts for automatic model download

### Audio I/O: COMPLETE
- miniaudio (header-only) for cross-platform audio
- Separate input and processing threads
- `AudioManager`, `AudioInput`, `AudioOutput`, `AudioDeviceManager`
- Device enumeration and selection

### Gap: The requirements specify "emotion modulation (calm, tense, urgent)" and "configurable voice profiles." The current implementation uses a single fixed voice model (Joe) with no emotion modulation or voice selection UI integration (ConfigPanel has TODOs for voice model changes).

---

## 5. DCS Integration

### Transport Layer: COMPLETE
- `DiscoExportInterface` supports both Named Pipes (primary, recommended) and UDP (legacy fallback)
- Named pipes: `\\.\pipe\DiscoExport` (receive) and `\\.\pipe\DiscoCommand` (send)
- UDP: port 7779 (receive), port 7780 (send)
- Connection callback system for aircraft detection
- Argument monitoring with delta callbacks

### Telemetry: COMPLETE
- `OwnshipState` is extremely comprehensive:
  - Flight data: IAS, TAS, Mach, altitude MSL/AGL, AOA, G-forces, vertical speed
  - Navigation: HSI, waypoints, heading
  - Engine: RPM (left/right), temperature, fuel flow, hydraulics
  - Mechanization: gear, flaps, speedbrake, hook, canopy, control surfaces
  - Weapons: station, cannon, chaff, flare
  - Warnings, position, nearby contacts

### Command Execution: COMPLETE (limited scope)
- CLICK protocol: `"CLICK <deviceId> <cmdId> <value>\n"`
- `DiscoCommandTable` loads action definitions from JSON
- Multi-click sequences with inter-step delays

### Lua Scripts: COMPLETE
- `dcs_scripts/Disco/DiscoExport.lua` — telemetry export
- `dcs_scripts/Disco/NamedPipe.lua` — pipe communication
- `dcs_scripts/Disco/DiscoArguments.lua` — argument discovery
- `dcs_scripts/Disco/DiscoDiscovery.lua` — discovery utility

---

## 6. UI

### wxWidgets GUI: COMPLETE
- `DiscoApp` entry point with `wxIMPLEMENT_APP`
- `MainFrame` with notebook tabs: Monitor, Checklist, Config, Debug
- Additional panels: Connection status, Mode display, Sound/audio
- Light/dark theme support
- Thread-safe: `UIEventQueue` for background-to-UI communication
- Stay-on-top window option
- Conditional compilation via `DISCO_NO_WX` for headless mode

### ConfigPanel TODOs:
- Save configuration changes (TODO: integrate with ConfigManager::Save)
- Mic device change propagation to VoiceManager
- Voice model change propagation to TTSManager

---

## 7. AI Crew Monitor

### Status: STUB/INCOMPLETE
- `ai_activity_state.h` defines activity states (Emergency, Tactical, Routine)
- `ai_crew_monitor.h/cpp` exists but implementation is minimal
- This is a Phase 6 feature (noted in TODO comments)

---

## 8. Test Coverage

### Total: 114 tests (59 unit + 55 integration), claimed 100% pass rate

#### Unit Tests (10 files):
- Pattern matching, aircraft module, mode system, thread-safe queue, UI events, checklist definition/library/manager, sequence definition, naming alignment

#### Integration Tests (4 files):
- Mode 1 direct control (13 tests) — full flow: Intent → Aircraft Validation → Command Table → DCS Send
- Mode 2 sequences (11 tests) — execution, pause/resume/abort
- Mode 7 checklists (13 tests) — challenge-response flow
- Information mode (18 tests) — all 9 query handlers

#### Gap: No tests for Modes 4, 5, 6, 8 (because they don't exist). No tests for weapon-related functionality. No tests for WSO/RIO functionality. No tests for F-14.

---

## 9. F-4E Control Coverage Analysis

### Reference Data vs. Implementation

| Metric | Reference Data | Command Table | F4EModule | Coverage |
|--------|---------------|---------------|-----------|----------|
| Total unique controls | 484 | 44 actions | 10 controls | 2.1% / 9.1% |
| Device systems | 30+ | 5 devices | 5 devices | — |

### Device Systems in Reference Data (f-4e_disco_controls.json):

| Device System | Controls | Mapped in Command Table | Status |
|--------------|----------|------------------------|--------|
| ICS (Intercom) | 15 | 0 | NOT MAPPED |
| ARC-164 (UHF Radio) | 48 | 0 | NOT MAPPED |
| IFF | 22 | 0 | NOT MAPPED |
| COUNTERMEASURES (ALE-40) | 22 | 0 | NOT MAPPED |
| COCKPITMECHANICS | 7 | 0 | NOT MAPPED |
| INPUTCONTROLS | 7 | 0 | NOT MAPPED |
| CLOCK | 4 | 0 | NOT MAPPED |
| RADAR ALTIMETER | 1 | 0 | NOT MAPPED |
| AOA SYSTEM | 4 | 0 | NOT MAPPED |
| INS (AN/ASN-63) | 6 | 0 | NOT MAPPED |
| Navigation Computer (AN/ASN-46A) | 11 | 0 | NOT MAPPED |
| GEAR AND HOOK | 12 | 4 (gear, hook, antiskid, emerg brake) | PARTIAL |
| INDICATORS AND LIGHTS | 3 | 1 (master caution reset) | PARTIAL |
| CANOPY CONTROLS | 6 | 0 | NOT MAPPED (canopy in command table uses wrong device) |
| ENGINE CONTROLS | 8 | 0 | NOT MAPPED |
| CONTROL SURFACES | 10 | 3 (speed brake, flaps/slats, rudder trim) | PARTIAL |
| OXYGEN SYSTEM | 8 | 0 | NOT MAPPED |
| WEAPONS | 47 | 8 (master arm, gun arm, station arms, delivery mode, weapon select, etc.) | PARTIAL |
| HUD (AN/ASG-26) | 5 | 0 | NOT MAPPED |
| RADAR (APQ-120) | 47 | 0 | NOT MAPPED |
| COMPASS SYSTEM | 6 | 0 | NOT MAPPED |
| ELECTRICS | 6 | 0 | NOT MAPPED |
| FUEL CONTROLS | 14 | 0 | NOT MAPPED |
| ATTITUDE REFERENCE | 4 | 0 | NOT MAPPED |
| EO TARGET DESIGNATOR | 12 | 0 | NOT MAPPED |
| ACCELEROMETER | 2 | 0 | NOT MAPPED |
| PITOT STATIC | 1 | 0 | NOT MAPPED |
| CADC | 1 | 0 | NOT MAPPED |
| MACH AND SPEED INDICATOR | 4 | 0 | NOT MAPPED |
| BAROMETRIC ALTIMETER | 5 | 0 | NOT MAPPED |
| ADI (ARU-11/A) | 2 | 0 | NOT MAPPED |
| CNI (AN/ASQ-19A) | 2 | 0 | NOT MAPPED |
| EMERGENCY ADI | 2 | 0 | NOT MAPPED |
| TACAN (AN/ARN-118) | 16 | 0 | NOT MAPPED |
| FLIGHT DIRECTOR COMPUTER | 3 | 0 | NOT MAPPED |
| HSI (AF/A24J-1) | 2 | 0 | NOT MAPPED |

### Critical Missing Systems:
1. **Radar (APQ-120)** — 47 controls including power, mode, range, scan pattern, display mode, pulse length, track mode, antenna elevation, stabilization, aspect, polarization, brightness/contrast. This is a core WSO system and a major requirement gap.
2. **Weapons** — 47 controls including individual station arm switches, delivery mode, weapon select knob, gun rate, bomb quantity/interval, drag coefficient, target altitude/range, release range, WRCS test mode, CW switch, interlock, emergency stores release, ARBCS, cursor panel, fuze arm, jettison selection, gun rounds, LABS controls. The requirements explicitly call out weapon commands like "Arm Sparrow", "Select Sidewinders", "Set ripple quantity 4" — none of these are mapped.
3. **UHF Radio (ARC-164)** — 48 controls for pilot and RIO radios including frequency knobs, channel selection, mode selector, volume, squelch. Radio tuning is a core requirement.
4. **TACAN** — 16 controls for navigation. "Tune TACAN 71X" is listed as a WSO example command.
5. **Engine Controls** — 8 controls for engine master switches, start switch, ignition, idle detents, fire test. Engine start is a core checklist item.
6. **Fuel System** — 14 controls for tank selection, refueling, fuel dump, boost pumps.
7. **Countermeasures (ALE-40)** — 22 controls for chaff/flare programs, burst count/interval, salvo count/interval, ripple release, dispense.
8. **IFF** — 22 controls for master mode, Mode 4, M1/M2/M3/MC codes, test functions.
9. **Navigation Computer** — 11 controls for position, wind, magnetic variation, target coordinates.
10. **INS** — 6 controls for align mode, power, status lights.

---

## 10. Summary by Requirement Area

| Requirement Area | Status | Details |
|-----------------|--------|---------|
| Mode 1: Direct Control | COMPLETE (limited) | 10 controls validated, 44 actions in command table, 484 available |
| Mode 2: Sequences | COMPLETE | 2 sequence files, 6 referenced (4 missing) |
| Mode 3: Information | COMPLETE | 9 query handlers, 5 query intents (4 missing) |
| Mode 4: Educational | NOT IMPLEMENTED | No code |
| Mode 5: WSO/RIO Direct | NOT IMPLEMENTED | No code |
| Mode 6: WSO/RIO Automation | NOT IMPLEMENTED | No code |
| Mode 7: Checklists | COMPLETE | 3 checklist files, 8 referenced (5 missing) |
| Mode 8: Banter | NOT IMPLEMENTED | No code |
| F-4E Weapons | PARTIAL | Catalog only, no command mappings, no intents |
| F-4E Checklists | COMPLETE | Extensive master checklist + 2 simplified |
| F-14 Support | NOT IMPLEMENTED | Intent JSON only, no module |
| Natural Language | COMPLETE | Phrase + regex matching, limited phrase coverage |
| TTS | COMPLETE | Sherpa-ONNX Piper, single voice, no emotion |
| ASR | COMPLETE | Sherpa-ONNX Zipformer + Silero VAD |
| DCS Integration | COMPLETE | Named Pipes + UDP, comprehensive telemetry |
| UI | COMPLETE | wxWidgets with tabs, themes, thread-safe |
| Tests | COMPLETE | 114 tests, 100% pass rate |
| Installer | COMPLETE | DiscoInstaller subproject |

---

## 11. Priority Recommendations

### High Priority (Core Functionality Gaps)
1. **Weapon command table entries** — The requirements explicitly list weapon commands as examples. Add command table entries for AIM-7, AIM-9, AGM-65, bombs, gun with proper device/cmd/value mappings from the reference data.
2. **Weapon intent definitions** — Add DirectControl intents for weapon selection and arming to `f4e_intents.json`.
3. **Missing sequence files** — Create the 4 referenced but missing sequence JSON files (hot start, A2A setup, A2G setup, shutdown).
4. **Missing checklist files** — Create the 5 referenced but missing checklist JSON files.

### Medium Priority (Missing Modes)
5. **Mode 4: Educational** — Implement step-by-step instructional mode using existing checklist content as source material.
6. **Mode 5: WSO/RIO Direct** — Implement WSO control path with radar, TACAN, and weapon system controls.
7. **Mode 6: WSO/RIO Automation** — Implement autonomous task execution for target engagement.

### Lower Priority (Enhancements)
8. **Mode 8: Banter** — Implement context-aware banter engine.
9. **F-14 Module** — Implement C++ module for F-14 Tomcat.
10. **Emotion modulation** — Add TTS emotion support.
11. **Voice profile selection** — Complete ConfigPanel TODOs for voice model changes.
12. **Expand control coverage** — Map more of the 484 available controls, prioritizing ICS, UHF radio, engine controls, and fuel system.

---

## 12. Known TODOs in Codebase

| Location | TODO | Impact |
|----------|------|--------|
| `src/core/application.cpp:617` | Phase 6: WSO AI RWR launch detection not wired | Low |
| `src/sequencing/SequenceRunner.cpp:145` | Phase 6: Live-state condition guards not implemented | Medium |
| `src/conversation/intent_resolver.cpp:42` | Load patterns from file (currently hardcoded) | Low |
| `src/ui/ConfigPanel.cpp:204` | Post command to VoiceManager for mic device change | Low |
| `src/ui/ConfigPanel.cpp:212` | Post command to TTSManager for voice model change | Low |
| `src/ui/ConfigPanel.cpp:271` | Integrate with ConfigManager::Save | Low |
| `src/core/config_manager.cpp:61` | Sample rate validation with nested keys | Low |
| `DiscoFlightAssistant.h` | TODO: Reference additional headers | Trivial |
