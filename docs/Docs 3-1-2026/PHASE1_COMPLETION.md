# Disco — DCS-BIOS Migration: Phase 1 Completion
**Date:** March 2026  
**Branch:** dcsconnection  
**Build status:** ✅ CLEAN — zero errors, zero warnings

---

## What Was Done

### Files Deleted
| File | Reason |
|---|---|
| `src/dcs/DCSBIOSInterface.h` | Core DCS-BIOS binary protocol — fully replaced |
| `src/dcs/DCSBIOSInterface.cpp` | Core DCS-BIOS binary protocol — fully replaced |

### Files Modified
| File | Change |
|---|---|
| `CMakeLists.txt` | Removed `DCSBIOSInterface.cpp` and `.h` from build lists |
| `src/core/application.h` | Removed `DCSBIOSInterface` forward decl, `GetDCSBIOS()` accessor, `dcsBios_` member, `InitializeDCS()` declaration; added Phase 3 placeholder comment |
| `src/core/application.cpp` | Removed `#include`, `InitializeDCS()` function, all `dcsBios_.get()` call sites in `InitializeSequencing()`, `InitializeIntentPipeline()`, `ShutdownSubsystems()` |
| `src/conversation/IntentPipeline.h` | Removed `DCSBIOSInterface*` constructor param and `dcs_` member |
| `src/conversation/IntentPipeline.cpp` | Removed include, updated constructor, removed `dcs_->SendControl()` fallback from `HandleDirectControl()` |
| `src/modes/direct_control_mode.h` | Replaced `DCSBIOSInterface*` with `DiscoExportInterface*` (Phase 3 type slot) |
| `src/modes/direct_control_mode.cpp` | Removed include, updated constructor, replaced `SendControl()` with stub noting Phase 5 |
| `src/sequencing/SequenceRunner.h` | Removed `DCSBIOSInterface*` from constructor; removed `dcs_` member; Phase 5 placeholder |
| `src/sequencing/SequenceRunner.cpp` | Removed include, updated constructor, condition check and `SendControl()` replaced with no-op stubs |
| `src/ui/DiscoConnectionPanel.cpp` | "DCS-BIOS Connection" → "DCS Connection"; "UDP Port: 7778" → "Export Port: 7779  \| Command Port: 7780" |
| `src/ui/DiscoConnectionPanel.h` | Updated file-level comment |
| `src/ui/DiscoDebugPanel.h` | `AppendDCSBIOS()` → `AppendCommand()` |
| `src/ui/DiscoDebugPanel.cpp` | "DCS-BIOS Code" → "Commands"; renamed method |
| `src/ui/DebugPanel.h` | `m_biosStream` → `m_commandStream`; `AppendBiosLine` → `AppendCommandLine`; `OnBIOSMessage` → `OnCommandSent`; `MAX_BIOS_LINES` → `MAX_COMMAND_LINES` |
| `src/ui/DebugPanel.cpp` | "DCS-BIOS Stream:" → "Commands:"; all method/field renames |
| `src/ui/disco_ui_state.h` | `bios_stream` → `command_stream`; `MAX_BIOS_LINES` → `MAX_COMMAND_LINES`; `AddBIOSMessage()` → `AddCommandSent()` |
| `src/ui/disco_ui_state.cpp` | Renamed `AddBIOSMessage()` → `AddCommandSent()` |
| `src/ui/ui_event_queue.h` | `BIOS_DEBUG_LINE` → `COMMAND_SENT`; `BiosDebugLine()` → `CommandSent()` |
| `src/ui/ui_event_queue.cpp` | Renamed `BiosDebugLine()` → `CommandSent()` |
| `src/ui/MainFrame.cpp` | `AppendDCSBIOS()` → `AppendCommand()`; `AddBIOSMessage()` → `AddCommandSent()`; `BIOS_DEBUG_LINE` → `COMMAND_SENT` |

---

## Post-Phase-1 Application Behavior

- **Connection tab:** Shows red light. Label says "Not Connected". Port
  display updated to "Export Port: 7779 | Command Port: 7780".
- **Debug tab:** "Commands" box is empty (nothing sends to it yet).
  "Received" box still shows ASR transcripts normally.
- **Voice pipeline:** Fully functional. ASR + TTS work.
- **Mode tab:** Fully functional.
- **Sound tab:** Fully functional.
- **Sequences / Checklists:** Run normally — TTS steps speak; DCS control
  write steps log a "Phase 5 pending" message instead of sending.

---

## What Is NOT Done Yet (Phased)

| Phase | What | Status |
|---|---|---|
| Phase 2 | `DiscoExport.lua` and `DiscoArguments.lua` Lua plugin | ✅ DONE (dcs_scripts/) |
| Phase 3 | `DiscoExportInterface` C++ receiver class | TODO |
| Phase 4 | Connection light + aircraft name from JSON stream | TODO |
| Phase 5 | `SendClick()` wired through `DiscoExportInterface` | TODO |
| Phase 6 | Argument monitoring callbacks | TODO |
| Phase 7 | Debug panel shows outbound commands | TODO |
| Phase 8 | Installer + user docs | TODO |

---

## Phase 1 Complete Criteria (all met)

- ✅ Zero `DCSBIOSInterface` references in any `.cpp` or `.h` source file
- ✅ `DCSBIOSInterface.h` deleted from disk
- ✅ `DCSBIOSInterface.cpp` deleted from disk
- ✅ CMakeLists.txt no longer lists either file
- ✅ Build succeeds with zero errors
- ✅ All "DCS-BIOS" UI labels updated to neutral equivalents
- ✅ `BIOS_DEBUG_LINE` / `AppendDCSBIOS` / `AddBIOSMessage` fully renamed
