---
applyTo: "**/CMakeLists.txt"
---
# CMake Constraints
* **Macros:** Exclusively use `DISCO_*` prefixes for options (e.g., `DISCO_BUILD_AUDIO`). Never generate `JESTER_*`.
* **Dependencies:** * Link `ws2_32` `PRIVATE` to any target using `DiscoExportInterface` or `disco_core` network features.
  * Link `disco_voice_engine` `PRIVATE` if using `voice_manager` (`DISCO_BUILD_AUDIO`).
* **Environment:** Enforce x64 only, MSVC, C++20.
* **Hygiene:** Gate legacy targets (e.g., `sequence_checklist_test`) behind OFF-by-default options.