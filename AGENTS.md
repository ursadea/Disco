# Disco Flight Assistant — AI Coding Agent Rules

## Language & Build
- C++20, CMake 3.20+, x64 Windows only (DCS requirement)
- Use Ninja or Visual Studio generators
- All new code targets the `disco_core` modular library structure
- Keep feature libraries separate: base, dcs, voice, UI

## Architecture Rules
- Entry points: `src/ui/DiscoApp.cpp` (GUI) and `DiscoFlightAssistant.cpp` (console/headless)
- Main application class: `disco::Application` (`src/core/application.h`)
- Voice processing and command execution must remain decoupled
- DCS communication is isolated behind the integration layer (UDP port 7780 + Lua)
- UI (wxWidgets) is optional — core functionality must work headless

## Data-Driven Design
- Behavior belongs in JSON, not code. Avoid hardcoding commands, patterns, or sequences.
- Config locations:
  - `data/F4E_CommandTable.json` — aircraft command mappings
  - `data/intents/` — voice patterns and queries
  - `data/checklists/` — checklist definitions
  - `data/sequences/` — mission sequences
  - `data/config/` — runtime config
- New aircraft/commands are added via JSON only — no code changes required

## Dependencies
- JSON: `nlohmann/json`
- Audio: `miniaudio` (header-only)
- Voice: Sherpa-ONNX (primary), eSpeak NG (fallback)
- Networking: `ws2_32` (Windows sockets)
- UI: wxWidgets (conditional compile)
- Testing: Google Test v1.14.0
- Do not introduce new dependencies without strong justification

## Error Handling
- All entry points must have top-level exception handling
- Log errors throughout; never fail silently
- Provide fallback mechanisms (e.g., eSpeak NG if Sherpa-ONNX unavailable)
- Installer operations must support rollback

## Testing
- Maintain 100% pass rate across all tests (currently 114)
- New features require corresponding Google Test coverage
- Do not merge code that breaks existing tests

## Performance Targets
- Speech-to-action latency: ≤400ms
- Memory footprint: ~200MB
- CPU usage: 5–15%
- Do not introduce changes that degrade these baselines

## Code Style
- Namespace: `disco::`
- Prefer composition and modular design over monolithic classes
- Conditional compilation via CMake build options, not `#ifdef` sprawl
- Keep installer logic (DiscoInstaller/) fully separate from core app logic
