# Disco Flight Assistant — AI Coding Agent Rules

## Language & Build
- C++20, CMake 3.20+, x64 only (CMake aborts x86 builds with a fatal error)
- Preferred builds:
  - Windows: `cmake --preset x64-release` or `cmake --preset x64-debug` (Ninja-based)
  - Linux: `cmake --preset linux-release` or `cmake --preset linux-debug`
- `Makefile` is for `nmake` and references a non-standard Visual Studio generator string; prefer the CMake presets
- Useful build options: `DISCO_BUILD_TESTS`, `DISCO_BUILD_IO_TESTS`, `DISCO_BUILD_UI`, `DISCO_BUILD_INSTALLER`, `DISCO_DOWNLOAD_MODELS`
- Default runtime config is resolved relative to the executable: `data/config/config.json`

## Entry Points
- GUI entry point: `src/ui/DiscoApp.cpp` via `wxIMPLEMENT_APP(DiscoApp)`
- Console/headless fallback: `DiscoFlightAssistant.cpp` (active only when `DISCO_NO_WX` is defined)
- Main application class: `disco::Application` in `src/core/application.h`

## Architecture Rules
- Voice processing and command execution must remain decoupled
- DCS communication: UDP 7779 (telemetry DCS → Disco), UDP 7780 (commands Disco → DCS); see `dcs_scripts/Disco/DiscoExport.lua`
- UI is optional: core functionality must work headless
- Keep installer logic in `DiscoInstaller/` fully separate from core app logic

## Modular Library Structure
- `disco_core_base` — logging, config, events, and the thread-safe `UIEventQueue`
- `disco_core_dcs` — UDP/DCS integration, links `disco_io`
- `disco_core_voice` — audio/voice (requires miniaudio + Sherpa-ONNX)
- `disco_core_ui` — wxWidgets UI layer; depends on `disco_core` (which contains the `Application` orchestrator)
- `disco_core` — unified static library linking `disco_core_base`, `disco_core_dcs`, and the remaining core logic (conversation, modes, aircraft, sequencing, `Application`)
- `disco_io` — standalone DCS command/telemetry library in `disco-io/`

## Data-Driven Design
- Behavior belongs in JSON; do not hardcode commands, patterns, or sequences
- Aircraft command definitions:
  - `disco-io/data/F-4E.json` — canonical registry used by `disco_io` command dispatch
  - `data/controls/f4e_controls.json` — legacy DCS-BIOS-style control definitions
- Voice intents: `data/intents/f4e_intents.json` (pilot) and `data/intents/f14_intents.json`
- Information queries: `data/intents/f4e_queries.json`
- Checklists: `data/checklists/`
- Sequences: `data/sequences/`
- Runtime config: `data/config/config.json`
- New aircraft/actions are added via JSON only — no code changes required

## Dependencies
- JSON: `nlohmann/json` (FetchContent)
- Audio: `miniaudio` header-only, auto-downloaded by CMake
- Voice: Sherpa-ONNX prebuilt DLLs in `voice_engine/external/sherpa-onnx/`; eSpeak-NG fallback
- Networking: `ws2_32` on Windows; POSIX sockets on Linux (`pthread` for threading)
- UI: wxWidgets 3.2.6 prebuilt binaries on Windows; system wxGTK on Linux
- Testing: Google Test v1.14.0 (FetchContent)
- Do not introduce new dependencies without strong justification

## Error Handling
- All entry points must have top-level exception handling
- Log errors throughout; never fail silently
- Provide fallback mechanisms (e.g., eSpeak NG if Sherpa-ONNX unavailable)
- Installer operations must support rollback

## Testing
- Maintain 100% pass rate across all tests
- Test executables: `disco_tests` (unit), `disco_integration_tests` (modes/WSO), `disco_io_unit_tests`
- Run with `ctest` or execute the binaries directly from the build output directory
- Linux tests: configure with `cmake --preset linux-release -DDISCO_BUILD_TESTS=ON -DDISCO_BUILD_IO_TESTS=ON`, then run `ctest --output-on-failure`
- New features require corresponding Google Test coverage

## Performance Targets
- Speech-to-action latency: ≤400ms
- Memory footprint: ~200MB
- CPU usage: 5–15%
- Do not introduce changes that degrade these baselines

## Code Style
- Namespace: `disco::` (disco-io uses `disco_io::`)
- Prefer composition and modular design over monolithic classes
- Conditional compilation via CMake options, not `#ifdef` sprawl

## Build Gotchas
- Voice models, wxWidgets, and miniaudio are downloaded automatically by CMake and are gitignored; do not commit them
- `voice_engine/models/` is gitignored and auto-populated; it may not exist in a fresh clone
- Installer build requires 7-Zip (`7z.exe`) and release payload from `out/build/x64-release`; build the release preset before building the installer
- Linux builds use system wxGTK and require a POSIX socket-capable toolchain; audio, voice, and installer are disabled by default (`DISCO_BUILD_AUDIO=OFF`, `DISCO_BUILD_INSTALLER=OFF`)
- `voice_engine/external/sherpa-onnx/` contains Windows DLLs; do not copy them on Linux builds
