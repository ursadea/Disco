# Disco Flight Assistant - GitHub Copilot Instructions

## Project Overview
Disco Flight Assistant is a C++20 voice-controlled assistant for DCS (Digital Combat Simulator). This is a **MIGRATION IN PROGRESS** project transitioning from legacy "Jester" naming to "Disco" naming, and consolidating duplicate subsystem implementations.

## Critical Rules - ALWAYS Follow

### 1. Naming and Branding
- **ALWAYS** use "Disco" for product/project naming, NEVER "Jester"
- **ALWAYS** use `DISCO_*` for all macro names (e.g., `DISCO_BUILD_TESTS`, `DISCO_BUILD_AUDIO`, `DISCO_BUILD_UI`)
- **NEVER** use `JESTER_*` macros - these are legacy and being phased out
- Update any legacy "Jester" references you encounter to "Disco"
- Class/namespace prefixes: Use `Disco` prefix (e.g., `DiscoExportInterface`, `DiscoCommandTable`)

### 2. Subsystem Implementation Preferences (USE NEW, NOT LEGACY)

#### Sequencing/Checklist Engine
- ✅ **USE**: `src/sequencing/*` (new implementation)
  - `ChecklistDefinition`, `ChecklistLibrary`, `ChecklistManager`
  - `SequenceDefinition`, `SequenceRunner`
- ❌ **AVOID**: `src/sequences/*` (legacy, being removed)
  - Do NOT reference legacy sequence API headers

#### Intent/Conversation Pipeline
- ✅ **PREFER**: Modern phrase-based pipeline
  - `PhraseResolver` + `IntentPipeline`
  - `IntentResolver`
- Pattern-based system (`PatternMatcher`, `ConversationManager`) exists but create new features in phrase pipeline

#### DCS Integration
- ✅ **PREFER**: Export interface stack
  - `DiscoExportInterface` + `DiscoCommandTable`
  - JSON telemetry + CLICK commands
- Older `DCSConnection`/`DCSManager`/`DCSState` exists but new code should use export interface

#### Audio/Voice
- ✅ **USE**: `src/audio/voice_manager.*`
  - Wraps `voice_engine` (DiscoASR/DiscoTTS)
  - Uses miniaudio for capture/playback
- ❌ **AVOID**: Separate `src/asr` and `src/tts` manager paths (legacy architecture)

### 3. Build System and Dependencies

#### CMake Target Linking
**CRITICAL**: When adding code that uses these subsystems, ensure proper linking:

```cmake
# If using DiscoExportInterface (UDP/sockets):
target_link_libraries(your_target PRIVATE ws2_32)

# If using voice_manager.cpp (when DISCO_BUILD_AUDIO is ON):
target_link_libraries(your_target PRIVATE disco_voice_engine)

# Standard pattern for new targets:
target_link_libraries(your_target 
    PRIVATE 
        disco_core
        ws2_32                    # If using DCS export/network
        disco_voice_engine       # If using voice features
        nlohmann_json::nlohmann_json
)
```

#### Feature Flags
- Use existing flags: `DISCO_BUILD_TESTS`, `DISCO_BUILD_AUDIO`, `DISCO_BUILD_UI`
- Guard optional code with `#ifdef DISCO_BUILD_AUDIO`, etc.
- Do NOT create new `JESTER_*` flags

#### Library Architecture
- `disco_core` is currently a monolith (being refactored)
- Future architecture: `disco_core_base`, `disco_core_dcs`, `disco_core_voice`, `disco_core_ui`
- When adding features, consider which layer they belong to

### 4. C++ Standards and Practices

#### Language Version
- **C++20 standard** - use modern features appropriately
- Compiler: MSVC (Visual Studio 2026)
- Architecture: **x64 ONLY** (never x86/32-bit)

#### Code Organization
```cpp
// Header guards - use #pragma once
#pragma once

// Namespace structure
namespace disco {
    // Use disco namespace for all project code
}

// Class naming
class DiscoClassName {  // Prefix with Disco
public:
    void Initialize();  // Proper initialization pattern
private:
    // member variables with m_ prefix common
};
```

#### CRITICAL: Class Initialization
**Known Bug Pattern to Avoid:**
```cpp
// ❌ BAD - This is the F4EModule bug:
class F4EModule : public AircraftModule {
public:
    F4EModule() = default;  // Constructor doesn't call init methods!
    
    void InitializeControls();
    void InitializeWeapons();
    void InitializeChecklists();
};

// ✅ GOOD - Always call initialization in constructor:
class F4EModule : public AircraftModule {
public:
    F4EModule() {
        InitializeControls();
        InitializeWeapons();
        InitializeChecklists();
    }
    
private:
    void InitializeControls();
    void InitializeWeapons();
    void InitializeChecklists();
};
```

### 5. Testing

#### Test Framework
- Google Test (GTest v1.14.0)
- CTest for test discovery

#### Creating Tests
```cmake
# Add new tests:
add_executable(your_test_name tests/your_test.cpp)
target_link_libraries(your_test_name 
    PRIVATE 
        disco_core
        ws2_32              # Add if test uses network/DCS
        GTest::gtest_main
)
add_test(NAME your_test_name COMMAND your_test_name)
```

**IMPORTANT**: New tests should NOT include legacy headers:
- ❌ Don't include: `src/sequences/sequence_runner.h`
- ✅ Do include: `src/sequencing/SequenceRunner.h`

### 6. Data and Configuration

#### File Formats
- **JSON** for all configuration (using nlohmann/json)
- Intents: `data/intents/*.json`
- Patterns: `data/patterns/*.json`
- Command tables: `*_CommandTable.json` (e.g., `F4E_CommandTable.json`)
- Checklists: Modern format with `id`, `name`, `items[]` with `challenge`/`response`

#### Resource Naming Consistency
**CRITICAL**: Maintain alignment between:
1. Intent control IDs (in pattern/intent JSON)
2. Aircraft control names (in C++ aircraft modules)
3. Command table action names (in CommandTable JSON)

Example:
```json
// data/intents/flight_controls.json
{
    "intent": "control_landing_gear",
    "controlId": "LANDING_GEAR_TOGGLE"
}

// data/F4E_CommandTable.json
{
    "actions": {
        "LANDING_GEAR_TOGGLE": { "device": 1, "code": 100 }
    }
}
```

```cpp
// src/aircraft/F4EModule.cpp
void F4EModule::InitializeControls() {
    controls_["LANDING_GEAR_TOGGLE"] = ControlInfo{...};
}
```

### 7. Third-Party Dependencies

#### Available Libraries
- **nlohmann/json** - JSON parsing (always available)
- **miniaudio** - Audio subsystem (header-only)
- **wxWidgets** - UI (optional, requires DISCO_BUILD_UI)
- **Sherpa-ONNX** - TTS/ASR via voice_engine
- **GTest** - Testing (when DISCO_BUILD_TESTS enabled)

#### System Libraries (Windows)
- Always available: `user32`, `ws2_32`, `winmm`, `ole32`, `comctl32`, `rpcrt4`, `oleaut32`, `uuid`

### 8. Common Patterns and Anti-Patterns

#### ✅ Good Patterns
```cpp
// Thread-safe event queue usage
eventQueue_.push(EventType::YourEvent, payload);

// Mode system
auto mode = modeController_->GetCurrentMode();
if (mode == Mode::DirectControl) { ... }

// Voice integration
voiceManager_->ProcessTranscript(text);
voiceManager_->Speak(response);

// DCS command sending
exportInterface_->SendClick(deviceId, code, value);
```

#### ❌ Anti-Patterns to Avoid
```cpp
// Don't mix old and new APIs
#include "sequences/sequence_runner.h"  // LEGACY
#include "sequencing/SequenceRunner.h"  // NEW - use this

// Don't create JESTER_ macros
#ifdef JESTER_BUILD_AUDIO  // ❌ WRONG
#ifdef DISCO_BUILD_AUDIO   // ✅ CORRECT

// Don't use generic class names without Disco prefix
class ExportInterface { ... };     // ❌ WRONG
class DiscoExportInterface { ... }; // ✅ CORRECT
```

### 9. Current Known Issues (Don't Replicate)

1. **F4EModule initialization bug** - defaulted constructor doesn't call Init methods
2. **Dependency propagation** - disco_core doesn't properly propagate ws2_32 and disco_voice_engine to consumers
3. **Duplicate implementations** - multiple subsystems have old and new versions
4. **Macro naming drift** - DISCO_* vs JESTER_* inconsistency
5. **Stale test targets** - some tests reference removed APIs

When writing code, actively avoid these patterns.

### 10. File Organization

```
disco/
├── src/
│   ├── core/              # Application lifecycle, main loop
│   ├── conversation/      # Intent pipeline (PREFER phrase-based)
│   ├── dcs/              # DCS integration (PREFER export interface)
│   ├── audio/            # Voice (USE voice_manager.*)
│   ├── sequencing/       # NEW checklist/sequence engine ✅
│   ├── sequences/        # LEGACY - being removed ❌
│   ├── modes/            # Mode controller, aircraft modules
│   ├── ui/               # wxWidgets UI
│   ├── asr/              # LEGACY ASR ❌
│   └── tts/              # LEGACY TTS ❌
├── voice_engine/         # Sherpa-ONNX wrapper
├── data/                 # JSON config, intents, patterns
├── tests/                # Unit tests
└── demos/                # Demo executables

```

## When Suggesting Code Changes

1. **Check subsystem** - Is this new or legacy? Use only new implementations
2. **Check dependencies** - Add ws2_32 if using network, disco_voice_engine if using audio
3. **Check naming** - Use Disco/DISCO_*, never Jester/JESTER_*
4. **Check initialization** - Classes with Init methods must call them in constructor
5. **Check resource alignment** - Intent IDs, control names, and command table entries must match

## Migration Awareness

This codebase is actively consolidating:
- src/sequences → src/sequencing (prefer new)
- JESTER_* → DISCO_* (use new)
- Multiple DCS stacks → export interface (prefer new)
- Multiple voice stacks → voice_manager (prefer new)

When suggesting changes, push toward the new architecture, not the legacy one.
