# Phase 3 Demo Cleanup — Unified CLI Harness

Implemented a consistent CLI style for non-GTest demo executables:

- `--help`
- `--non-interactive`
- `--timeout <sec>`

## Shared helper

Added `tests/demo_cli.h` with:
- `ParseDemoCliArgs(...)`
- `PrintDemoCliHelp(...)`
- `TimedOut(...)`

## Updated demos

| Demo | `--help` | `--non-interactive` | `--timeout` |
|---|---:|---:|---:|
| `conversation_demo` | ✅ | ✅ | ✅ |
| `modes_demo` | ✅ | ✅ (implicit, scripted) | ✅ (accepted; no long loop) |
| `aircraft_test` | ✅ | ✅ | ✅ |
| `audio_demo` | ✅ | ✅ | ✅ |
| `asr_demo` | ✅ | ✅ | ✅ |
| `ai_monitor_demo` | ✅ | ✅ | ✅ |
| `dcs_demo` | ✅ | ✅ (mock default) | ✅ |
| `voice_integration_demo` | ✅ | ✅ | ✅ |
| `sequence_checklist_test` | ✅ | ✅ | ✅ |

## Additional coverage added

Created new GTests:
- `tests/unit/test_thread_safe_queue.cpp`
  - Covers `Push`, `TryPop`, and new `PushBounded` behavior.
- `tests/unit/test_ui_event_queue.cpp`
  - Covers UI event factory payload/typing behavior.

Updated CMake:
- Added both new unit test files to `disco_tests` target.

## Validation

- Build: successful
- Unit test discovery/run: successful
