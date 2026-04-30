# Disco Flight Assistant — Codebase Status Report

**Date:** 2026-04-29  
**Scope:** Codebase audit against `DISCO_FUNCTIONAL_REQUIREMENTS.md` v1.0  
**Analyst:** OpenCode AI Agent

---

## Executive Summary

The codebase has a solid architectural foundation with the voice pipeline, DCS integration, and basic cockpit control fully functional. However, **4 of 8 operating modes are entirely absent**, significant F-4E weapon and WSO functionality is missing, and several key subsystems contain acknowledged stubs that prevent them from working correctly in production.

---

## Mode-by-Mode Status

### Mode 1 — Direct Pilot Control
**Status: Partially Complete (~60%)**

**What works:**
- `direct_control_mode.cpp` dispatches voice commands through `DiscoIO` to DCS
- 13 F-4E controls defined: `GEAR`, `FLAPS`, `MASTER_ARM`, `HOOK`, `SPEED_BRAKE`, `CANOPY`, `NAV_LIGHT_SW`, `LANDING_LIGHT_SW`, `TAXI_LIGHT_SW`, `THROTTLE_LEFT/RIGHT`
- Confirmation phrases (Roger/Wilco/Copy/Check) are randomized

**What's missing:**
- **All weapon commands** from the requirements are absent: "Arm Sparrow", "Select Sidewinders", "Set ripple quantity 4", "Set interval 50ms", "Gun selected", "Maverick power on", "Maverick uncage" — none are in `data/controls/f4e_controls.json` or `data/intents/f4e_intents.json`
- **Radar commands** are absent: no radar mode selection, radar standby, or A/G mode controls
- **Cold start is not voice-accessible** — `cold_start_f4e.json` exists in `data/sequences/` but there is no matching intent entry in `f4e_intents.json`; it cannot be triggered by voice
- The `disco-io/data/F-4E.json` registry has hundreds of cockpit controls (ICS panel, weapons, radar, TACAN, etc.) but only 13 are exposed through the voice layer

---

### Mode 2 — Pilot Semi-Automation
**Status: Infrastructure Complete, Content ~20%**

**What works:**
- `SequenceRunner` is fully implemented with background threading, pause/resume/abort, and per-step TTS
- `f4e_rig_for_landing.json` (5 steps) triggers correctly from voice intent

**What's missing:**
- Only **2 sequences** exist out of the many required:
  - `cold_start_f4e.json` — **not wired to any voice intent**
  - `f4e_rig_for_landing.json` — works
- Missing sequences for all other required automation scenarios:
  - "Configure for bombing / bomb run" (master arm, bombs selected, ripple, interval, sight mode, radar A/G)
  - "Configure for air-to-air" / "Prep for bandits" / "Set up for dogfight"
  - "Fence in" / "Fence out"
  - "Hot pit ready"
- The requirements list 6+ semi-automation scenarios; only 1 is voice-triggerable

---

### Mode 3 — Information Mode
**Status: Substantially Complete (~80%)**

**What works:**
- `information_mode.cpp` handles fuel, IAS/TAS/Mach speed, MSL/AGL altitude, heading, vertical speed, G-force, engine states, aircraft type, and overall status
- `f4e_queries.json` has 5 query intents (fuel, speed, altitude, heading, status)
- Pipeline routes `QueryState` intents correctly
- Unknown subjects degrade gracefully ("I don't have that information available yet")

**What's missing:**
- "Distance to target?", "Radar contact bearing?", "Wind over deck?" — not implemented (limited by DCS telemetry, which the requirements acknowledge)
- Query intent vocabulary is limited; only exact subject keywords match

---

### Mode 4 — Educational Mode
**Status: Not Implemented (0%)**

No code exists for this mode. The `IntentPipeline` dispatch switch has no `Educational` case. No `educational_mode.h/.cpp` files exist. The `TrainingIntent` type is defined in `intent.h` but is never dispatched anywhere in the pipeline.

**What's missing:**
- An educational mode handler class
- Step-by-step guidance engine with pause-and-continue flow
- Continue triggers ("next", "go on", "got it")
- Educational content for documented scenarios: "How do I fire a Maverick?", "Walk me through carrier landing", "How do I start the engines?"

---

### Mode 5 — Direct WSO/RIO Control
**Status: Not Implemented (0%)**

No WSO/RIO mode handler exists. The `src/modes/` directory contains only `direct_control_mode`, `information_mode`, and `mode_handler` (base). No backseat system controls are defined anywhere.

**What's missing:**
- WSO/RIO mode handler class
- Backseat control definitions (radar modes, TACAN tuning, weapon station selection from rear)
- Any voice patterns for rear-cockpit systems: "Set flare program one", "Radar to pulse-doppler", "Tune TACAN 71X", "Set radar range 100 miles", "Switch to Phoenix"

---

### Mode 6 — WSO/RIO Task Automation
**Status: Not Implemented (0%)**

No autonomous WSO/RIO task execution exists. The requirements specify a full confirm → execute → report progress → confirm weapon release pipeline. No sequence definitions for WSO task automation exist.

**What's missing:**
- WSO task automation handler
- Target locking sequences
- Weapon engagement workflows (confirm intent → execute → report → confirm release)
- Any supporting data: sequences, intents, patterns

---

### Mode 7 — Interactive Checklists
**Status: Substantially Complete (~75%)**

**What works:**
- `ChecklistManager` is fully functional with challenge-response, 30s timeout auto-advance, and narrative item skipping
- `ChecklistLibrary` scans `data/checklists/` at startup
- `F-4E_CheckLists.json` (id: `f4e_master_checklist`) contains 190+ items covering Before Start, Start, After Start, Takeoff, Fence In/Out, Landing, Carrier Landing, After Landing, Shutdown, Air Refueling, and all major weapon employment checklists (AIM-7, AIM-9, AGM-65, Mk-82, rockets, etc.)
- 11 checklist intents in `f4e_intents.json` — all route to `f4e_master_checklist`

**What's missing:**
- **Individual targeted checklists are unreachable**: `f4e_engine_start.json` (7 items) and `landing_checklist_f4e.json` (4 items) exist but are never referenced by any intent — all 11 checklist intents point to the master checklist only
- There is no mechanism to navigate to a *specific section* within the master checklist (e.g., asking for the "landing checklist" starts the full 190-item master from item 1, not the landing section)
- Checklist suspend/resume on emergency (described in `src/ai_monitor/README.md`) is not implemented

---

### Mode 8 — Banter Mode
**Status: Not Implemented (0%)**

No banter engine, no banter pool data files, no context-aware commentary system. `aircraft_module.h` defines a `banter_pool` field in the aircraft module structure, but the F-4E module leaves it empty and nothing in the runtime reads or uses banter pools.

**What's missing:**
- Banter trigger detection (close call, radar lock, tanker approach, low altitude, etc.)
- Response selection engine with variety/non-repetition logic
- Banter content data files for F-4E
- Integration into any conversational flow

---

## Cross-Cutting Issues

### Natural Language Flexibility (Section 4)
**Status: Partial**

- Regex pattern matching and Jaccard similarity scoring are implemented
- Multiple phrase variants exist for most commands
- **`IntentResolver::DisambiguateIfNeeded()`** (`src/conversation/intent_resolver.cpp`) is a confirmed no-op stub — returns the intent unchanged; ambiguous commands are never clarified
- **`IntentResolver::LoadPatterns()`** is a confirmed do-nothing stub — the resolver never loads its own patterns (patterns are loaded via `ConversationSubsystem` through a separate `PatternLoader` path)
- Truly flexible natural language (as required: "Let's drop some iron", "Time to move some mud") is not supported — only the exact phrases listed in JSON files match

### AI Behavioral Principles (Section 5)

| Principle | Status | Notes |
|---|---|---|
| Immersion First | Partial | Some military phrasing; most responses are hardcoded single strings |
| Varied Responses | Weak | Roger/Wilco/Copy/Check rotation is the only variation; per-intent responses are fixed |
| No Robotic Repetition | Not addressed | No response history or anti-repetition logic |
| Honest Capability Boundaries | Partial | Unknown intents degrade gracefully |
| Modular per Aircraft | F-4E only | F-14 module is commented out in `aircraft_factory.cpp` |
| Fail Gracefully | Partial | Most failure paths produce TTS feedback |

### Modular Aircraft Architecture (Section 6)
**Status: F-4E Only**

- **F-4E:** Complete module with controls, checklists, 2 sequences, and intents
- **F-14:** `f14_intents.json` exists (14 intents), but the F-14 aircraft module is **commented out** in `aircraft_factory.cpp`. The `f14_rig_for_landing` sequence file and `f14_carrier_landing` checklist file referenced by those intents **do not exist**
- No other aircraft are supported

### TTS / ASR Design Goals (Section 7)

| Goal | Status | Notes |
|---|---|---|
| Low latency | Architecture supports it | Actual latency depends on model selection |
| Clear military-style voice | Supported | Via Sherpa-ONNX / eSpeak NG fallback |
| **Emotion modulation (calm/tense/urgent)** | **Not implemented** | No emotion or prosody control in `disco_tts.cpp` |
| Natural prosody | Model-dependent | No in-code prosody control |
| **Configurable voice profiles** | **Not implemented** | `config_manager.cpp` has a TODO for sample_rate validation; no profile switching |
| Low-confidence → request repeat | Implemented | Threshold 0.6 in `ConversationManager`, 0.55 in `IntentPipeline` |
| **Ambiguous → clarify** | **Not implemented** | `DisambiguateIfNeeded()` is a stub |
| Never guess weapon commands | **Not implemented** | No special protection for weapon-category commands |

### AI Crew Monitor / Jester Integration
**Status: Stub (Framework Only)**

`AICrewMonitor` (`src/ai_monitor/`) has the full class structure and monitoring thread, but:
- `DetectEmergency()` always returns `false`
- `DetectTacticalActivity()` always returns `false`
- The monitor is **not wired** into `ConversationManager` or `IntentPipeline` — commands are never checked against AI activity before execution
- No DCS-BIOS address mappings exist for fire warnings, hydraulic failures, radar lock states, or RWR threats

---

## Summary Table

| Requirement | Status | Notes |
|---|---|---|
| Mode 1 — Direct Control | Partial (~60%) | Basic controls work; weapons and radar absent |
| Mode 2 — Semi-Automation | Partial (~20%) | Infrastructure works; only 1 sequence is voice-accessible |
| Mode 3 — Information | Substantial (~80%) | Core telemetry queries work |
| Mode 4 — Educational | **Not implemented** | No code exists |
| Mode 5 — WSO/RIO Direct | **Not implemented** | No code exists |
| Mode 6 — WSO/RIO Automation | **Not implemented** | No code exists |
| Mode 7 — Checklists | Substantial (~75%) | Engine works; section targeting missing |
| Mode 8 — Banter | **Not implemented** | No code or data exists |
| F-4E weapon voice commands | **Not implemented** | Module declares weapons; no intents or controls defined |
| Cold start sequence (voice) | Partial | Sequence file exists; not wired to any voice intent |
| Semi-auto scenarios (bomb/a-a/fence) | **Not implemented** | No sequence files exist |
| Natural language flexibility | Partial | Pattern-only matching; disambiguation is a no-op stub |
| TTS emotion modulation | **Not implemented** | Not in voice engine |
| Ambiguous command clarification | **Not implemented** | Disambiguation is a confirmed no-op |
| F-14 support | **Not implemented** | Module commented out; required data files missing |
| AI crew priority / Jester integration | Stub only | Always returns idle; not wired to command pipeline |

---

## Prioritized Next Steps

Based on the gap analysis, the following work order is recommended:

1. **Wire cold start to a voice intent** — trivial; adds significant demo value immediately
2. **Add F-4E weapon voice commands** — `f4e_controls.json` + `f4e_intents.json` entries for Sparrow, Sidewinder, Gun, Maverick, ripple/interval settings
3. **Add missing semi-automation sequences** — "fence in/out", "configure for bombing", "configure for air-to-air" JSON files + intent entries
4. **Fix checklist section targeting** — route specific checklist intents to dedicated JSON files (or implement section-jump within master checklist)
5. **Implement Mode 4 (Educational)** — new mode handler + step/pause/continue engine + content
6. **Integrate AICrewMonitor** — wire into `IntentPipeline`; add real DCS-BIOS address mappings for emergency and tactical detection
7. **Implement Mode 5 (WSO/RIO Direct)** — new mode handler + backseat control definitions
8. **Implement Mode 8 (Banter)** — banter engine + F-4E banter data pool
9. **Implement Mode 6 (WSO/RIO Automation)** — highest complexity; requires Modes 5 + weapon commands first
10. **Fix `DisambiguateIfNeeded()`** — implement actual disambiguation for ambiguous matches
11. **Add TTS emotion modulation** — prosody/speed/pitch control in `disco_tts.cpp`
12. **Restore F-14 module** — uncomment in `aircraft_factory.cpp`; create missing sequence and checklist files

---

*End of report.*
