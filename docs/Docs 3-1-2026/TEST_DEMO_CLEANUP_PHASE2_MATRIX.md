# Phase 2 Test/Demo Cleanup Matrix

Scope: non-GTest executables under `tests/` (root-level demos/functional binaries).

## Matrix

| Target | Category | Decision | Action Applied | Reason |
|---|---|---|---|---|
| `conversation_demo` | Functional demo | **MODERNIZE** | Path resolution updated to locate `data/patterns/*.json` from any working directory | Prevent brittle `../../../` assumptions in VS/Ninja runs |
| `modes_demo` | Functional demo | **KEEP** | No code changes | Still validates mode controller + direct mode workflow |
| `aircraft_test` | Live integration demo | **KEEP** | No code changes | Useful live DCS hardware/command smoke test |
| `dcs_demo` | Functional/integration demo | **MODERNIZE** | Control-definition path resolution updated (`data/controls/f4e_controls.json`) | Avoid runtime failure when launched outside repo root |
| `audio_demo` | Functional demo | **KEEP** | No code changes | Canonical interactive audio subsystem demo |
| `test_miniaudio` | Functional demo (overlap) | **REMOVE** | Target removed from `CMakeLists.txt`, source deleted | Redundant with `audio_demo`; duplicate maintenance surface |
| `asr_demo` | Functional demo | **KEEP** | No code changes | Still validates ASR manager/event-bus behavior |
| `ai_monitor_demo` | Functional demo | **KEEP** | No code changes | Still validates AI monitor logic and event flow |
| `voice_integration_demo` | End-to-end demo | **MODERNIZE** | ASR/TTS model path resolution updated | Fixes working-directory fragility for real voice path |
| `sequence_checklist_test` | Functional demo | **MODERNIZE** | Sequence/checklist data path resolution updated | Prevents data-path failures in IDE launch contexts |
| `tts_test` (root tests/) | Legacy functional test | **REMOVE** *(Phase 1)* | Target removed + file deleted | Legacy Piper/ONNX pathing; no longer aligned with current voice stack |
| `simple_tts_audio_test.cpp` | Legacy functional file | **REMOVE** *(Phase 1)* | File deleted | Not used by CMake |

## Summary

- **Removed**: `test_miniaudio` (plus previously removed legacy TTS files).
- **Modernized**: `conversation_demo`, `dcs_demo`, `voice_integration_demo`, `sequence_checklist_test`.
- **Kept**: `modes_demo`, `aircraft_test`, `audio_demo`, `asr_demo`, `ai_monitor_demo`.

## Validation

- Workspace build: **successful**
- GoogleTests discovered/runnable via CTest remain intact.
