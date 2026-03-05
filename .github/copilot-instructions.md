# Disco Flight Assistant - Copilot Instructions

## Tech Stack & Environment
* Always write C++ code adhering to the C++20 standard.
* Assume an x64 architecture target (32-bit/x86 is not supported).
* CMake is the build system (minimum version 3.20), using Ninja and Visual Studio 2026 toolchain.
* Primary third-party libraries include nlohmann/json, wxWidgets (optional UI), GTest, and miniaudio.
* Voice features use Sherpa-ONNX, Piper models, and Zipformer.

## Naming Conventions & Deprecations (STRICT)
* **Product Naming:** The project is "Disco". Never use the legacy string "Jester" in logs, help strings, or comments.
* **Macros:** Always use `DISCO_` prefixes for macros and options (e.g., `DISCO_BUILD_TESTS`, `DISCO_BUILD_AUDIO`). 
* Never use or generate `JESTER_` macros; these are deprecated and cause silent branch failures.

## Architectural Rules (Modern vs Legacy)
The codebase is currently transitioning. Always prefer the modern implementations:
* **Sequencing:** Always use the new engine in `src/sequencing/` (SequenceDefinition, SequenceRunner). 
* Never include or reference headers from the legacy `src/sequences/` directory.
* **Checklists:** Use the modern Format-A-like structure (id, name, items array with challenge/response) processed by `ChecklistDefinition`.
* **DCS Integration:** Prefer the `DiscoExportInterface` and `DiscoCommandTable` (JSON telemetry + CLICK commands) over the older DCSConnection/DCSManager stack.
* **Voice/Audio:** Use `src/audio/voice_manager.*` which wraps `voice_engine`. Do not use the legacy `src/asr` or `src/tts` paths.

## Code Implementation Details
* **Aircraft Modules:** When creating or modifying Aircraft modules (e.g., `F4EModule`), ensure that initialization methods (like `InitializeControls`) are explicitly called in the constructor. Do not default constructors if internal vectors require initialization.