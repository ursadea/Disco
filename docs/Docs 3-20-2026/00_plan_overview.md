# Disco Flight Assistant — Copilot Implementation Plan
**Generated:** 2026-03-20  
**Source:** code_status.md  
**Target model:** Claude Sonnet 4.6 (via GitHub Copilot)

---

## How to Use These Files

Each file in this plan series corresponds to a priority tier from the Fix List in `code_status.md`. Work through the files **in order** — later fixes depend on critical ones being done first.

| File | Priority Tier | Fixes Covered |
|------|--------------|---------------|
| `01_critical_fixes.md` | 🔴 Critical | Fix 1, 2, 3 |
| `02_high_priority_fixes.md` | 🟠 High | Fix 4, 5 |
| `03_medium_priority_fixes.md` | 🟡 Medium | Fix 6, 7, 8 |
| `04_low_priority_fixes.md` | ⚪ Low / Tech Debt | Fix 9, 10, 11, 12 |

---

## System Summary for Copilot Context

Disco is a **C++20 voice-controlled DCS World copilot assistant** built with wxWidgets, CMake/Ninja/MSVC, Sherpa-ONNX (ASR + TTS), and a UDP link to a DCS Lua export script.

### Two Observed Symptoms at Time of Report
1. **DCS connection light stays red** — `DiscoExport.lua` is not running in DCS or not sending UDP packets to port 7779.
2. **Checklists run with no response** — `IntentPipeline::LoadAircraftIntents()` is never called, so every voice command resolves to `Unknown`.

### Key Files Quick Reference

| Path | Role |
|------|------|
| `src/core/application.cpp` | Central wiring: init, event bus, subsystem startup |
| `src/conversation/IntentPipeline.cpp` | Routes ASR text → intent → action |
| `src/sequencing/SequenceDefinition.cpp` | Loads sequence JSON files |
| `data/config/config.json` | Runtime configuration |
| `data/intents/f4e_intents.json` | F-4E voice command intent definitions |
| `data/intents/f4e_queries.json` | F-4E telemetry query intent definitions (orphaned) |
| `data/sequences/cold_start_f4e.json` | Cold start sequence (schema mismatch) |
| `data/sequences/f4e_rig_for_landing.json` | Landing rig sequence (schema mismatch) |
| `dcs_scripts/Disco/DiscoArguments.lua` | Cockpit arg monitoring table (placeholders) |
| `src/ui/DiscoSoundPanel.cpp` | Sound panel UI (no backend) |
| `src/audio/voice_manager.h` | VoiceManager interface |

---

## Recommended Workflow

1. Open the project in your IDE with GitHub Copilot active.
2. Open each plan file alongside the relevant source file(s) listed under **Files to Edit**.
3. Follow the numbered steps in order. Each step includes the exact change needed, the rationale, and any code sketch to guide Copilot.
4. Build and test after completing each **Fix** before moving to the next.
5. After completing `01_critical_fixes.md`, perform a full end-to-end smoke test (DCS connection light should go green, a checklist phrase should trigger a response).
