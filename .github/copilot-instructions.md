# Disco Flight Assistant - GitHub Copilot Instructions

## Project Overview
C++20 voice-controlled DCS assistant. **MIGRATION IN PROGRESS**: "Jester" → "Disco" naming, consolidating duplicate subsystems.

## Critical Rules - ALWAYS Follow

### 1. Naming Convention
- **ALWAYS** "Disco" / `DISCO_*` — **NEVER** "Jester" / `JESTER_*`
- Classes: `DiscoExportInterface`, `DiscoCommandTable`
- Macros: `DISCO_BUILD_TESTS`, `DISCO_BUILD_AUDIO`, `DISCO_BUILD_UI`
- Namespace: `namespace disco`

### 2. Use NEW Implementations (Not Legacy)

| Component | ✅ USE | ❌ AVOID |
|-----------|--------|----------|
| Sequences/Checklists | `src/sequencing/*` | `src/sequences/*` |
| Voice | `src/audio/voice_manager.*` | `src/asr/*`, `src/tts/*` |
| DCS Integration | `DiscoExportInterface` + `DiscoCommandTable` | `DCSConnection/Manager/State` |
| Intent Pipeline | `PhraseResolver` + `IntentPipeline` | (PatternMatcher exists but prefer phrase) |

### 3. Build Dependencies - CRITICAL

**Always link these when using disco_core:**
```cmake
target_link_libraries(your_target PRIVATE
    disco_core
    ws2_32                # Required for DCS network (DiscoExportInterface)
    disco_voice_engine    # Required if using voice_manager (DISCO_BUILD_AUDIO)
)
```
**Missing these causes unresolved symbol errors.**

### 4. Aircraft Module Initialization Bug - MUST FIX

```cpp
// ❌ CRITICAL BUG (current F4EModule):
class F4EModule : public AircraftModule {
    F4EModule() = default;  // Init methods never called!
};

// ✅ REQUIRED PATTERN:
class F4EModule : public AircraftModule {
    F4EModule() {
        InitializeControls();    // MUST call in constructor
        InitializeWeapons();
        InitializeChecklists();
    }
};
```

### 5. Resource Naming Alignment - CRITICAL

Control IDs MUST match exactly across ALL three layers:
1. Intent JSON: `"controlId": "LANDing_GEAR_DOWN"`
2. Command Table JSON: `"LANDING_GEAR_DOWN": {device, code, value}`
3. Aircraft C++: `controls_["LANDING_GEAR_DOWN"] = ...`

Use `UPPERCASE_WITH_UNDERSCORES` for all control/action names.

### 6. Data Format Standards

**Checklist (REQUIRED format):**
```json
{"id": "...", "name": "...", "items": [{"challenge": "...", "response": "..."}]}
```

**Legacy format (DON'T USE):** `{"checklist": "...", "steps": [...]}`

### 7. Code Standards

- C++20, MSVC, x64 ONLY (never x86)
- Headers: `#pragma once`
- Logging: `DISCO_LOG_INFO/ERROR/DEBUG()` (never cout/cerr)
- Feature guards: `#ifdef DISCO_BUILD_AUDIO`, `#ifdef DISCO_BUILD_UI`
- **No scripts (.bat/.ps1/.py) are allowed in the build system; only CMake is allowed.** Full build must include installer components and tests.

### 8. Common Anti-Patterns to AVOID

```cpp
// ❌ Wrong macro naming
#ifdef JESTER_BUILD_AUDIO

// ❌ Legacy includes
#include "sequences/sequence_runner.h"
#include "asr/ASRManager.h"

// ❌ Missing dependencies
target_link_libraries(demo PRIVATE disco_core)  // Missing ws2_32!

// ❌ Generic naming
class ExportInterface { };

// ❌ Mismatched control IDs
// Intent: "gear_down", CommandTable: "LANDING_GEAR_DOWN", Aircraft: "LandingGear"

// ✅ Correct patterns
#ifdef DISCO_BUILD_AUDIO
#include "sequencing/SequenceRunner.h"
#include "audio/voice_manager.h"
target_link_libraries(demo PRIVATE disco_core ws2_32 disco_voice_engine)
class DiscoExportInterface { };
// All layers use: "LANDING_GEAR_DOWN"
```

## File Organization Quick Reference
```
src/
├── core/          # App lifecycle
├── sequencing/    # ✅ NEW checklists/sequences
├── sequences/     # ❌ LEGACY - avoid
├── dcs/          # Use DiscoExportInterface
├── audio/        # Use voice_manager.*
├── modes/        # Aircraft modules - FIX initialization!
└── conversation/ # Use PhraseResolver

data/
├── intents/      # Intent patterns
├── checklists/   # Modern format only
├── sequences/    # Action sequences
└── aircraft/     # *_CommandTable.json
```

## Known Issues - Don't Replicate
1. F4EModule constructor doesn't call Init methods
2. disco_core doesn't propagate ws2_32/disco_voice_engine
3. DISCO_*/JESTER_* macro naming drift
4. Control ID naming misalignment

## Installer DCS Detection
- Prioritize registry-based detection for DCS, including Steam keys under HKCU/HKLM Eagle Dynamics DCS and OpenBeta paths.
- Avoid relying solely on filesystem heuristics.

## Installer Payload Work
- Use `miniz` from `external/miniz` (miniz.h and miniz.c/miniz.cpp) located at `C:\Users\conbe\DevProjects\repos\Disco\external\miniz` for installer payload work.

## When Suggesting Code
1. Check: New or legacy subsystem? (use NEW only)
2. Check: Link ws2_32 + disco_voice_engine?
3. Check: DISCO_* naming everywhere?
4. Check: Aircraft Init methods called in constructor?
5. Check: Control IDs match across all layers?

For detailed subsystem instructions, see `.github/instructions/*.md`
