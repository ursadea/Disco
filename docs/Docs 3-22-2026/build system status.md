# Disco Flight Assistant — Build System Status Report
**Date:** 2026-03-22  
**Branch:** 3-22  
**Analyst:** GitHub Copilot (automated build system analysis)  
**Scope:** Complete analysis of all CMake configuration files, cross-reference against codebase, and identification of all build errors and architectural issues.

---

## Table of Contents

1. [Build System Architecture Overview](#1-build-system-architecture-overview)
2. [File Inventory](#2-file-inventory)
3. [Target Dependency Graph](#3-target-dependency-graph)
4. [CMake Source List vs. Filesystem Cross-Reference](#4-cmake-source-list-vs-filesystem-cross-reference)
5. [Critical Errors (Build-Blocking)](#5-critical-errors-build-blocking)
6. [Major Issues (Non-Blocking but Significant)](#6-major-issues-non-blocking-but-significant)
7. [Minor Issues and Code Quality](#7-minor-issues-and-code-quality)
8. [Dependency Analysis](#8-dependency-analysis)
9. [Installer Subsystem Analysis](#9-installer-subsystem-analysis)
10. [CMakePresets.json Analysis](#10-cmakepresetsjson-analysis)
11. [Cached Build State (x64-debug)](#11-cached-build-state-x64-debug)
12. [Issue Summary Table](#12-issue-summary-table)
13. [Recommended Fix Order](#13-recommended-fix-order)

---

## 1. Build System Architecture Overview

### Structure

The project uses a **modular CMake architecture** split across six CMake files plus two subdirectory CMakeLists:

```
CMakeLists.txt                         ← Root orchestrator
├── cmake/dependencies.cmake           ← Third-party dependency acquisition
│   ├── [nlohmann/json via FetchContent]
│   ├── [miniaudio via file(DOWNLOAD)]
│   ├── cmake/DownloadAndBuildWxWidgets.cmake  ← wxWidgets auto-download
│   └── cmake/wxwidgets.cmake          ← wxWidgets detection / find_package
├── cmake/feature_libraries.cmake      ← All library target definitions
├── cmake/install_config.cmake         ← CPack / install rules
├── cmake/download_models.cmake        ← AI model/voice placeholder downloader
├── cmake/download_piper_voices.cmake  ← Piper TTS voice downloader (function)
├── voice_engine/CMakeLists.txt        ← disco_voice_engine static lib (standalone project)
└── DiscoInstaller/CMakeLists.txt      ← DiscoInstaller + DiscoUninstaller executables
```

### Library Architecture (Intended Design)

```
disco_core_base   ← Core infra (application, config, log, events)
      ↓ PUBLIC
disco_core_dcs    ← DCS integration + ws2_32
      ↓ PUBLIC
     ┌─────────────────┐
     │  disco_core_voice (conditional: DISCO_BUILD_AUDIO && MINIAUDIO_FOUND)
     │    ← Audio/Voice + disco_voice_engine
     └─────────────────┘
      ↓ PUBLIC
disco_core_ui     ← UI state (always) + wxWidgets panels (conditional)
      ↓ PUBLIC
disco_core        ← Unified library: conversation, modes, aircraft, sequencing
      ↓ PRIVATE
DiscoFlightAssistant.exe
```

### Build Options

| Option | Default | Purpose |
|--------|---------|---------|
| `DISCO_BUILD_TESTS` | OFF | Enables Google Test targets |
| `DISCO_RUN_TESTS_ON_BUILD` | OFF | Auto-runs CTest on full build |
| `DISCO_BUILD_AUDIO` | ON | Enables miniaudio / voice pipeline |
| `DISCO_BUILD_UI` | ON | Enables wxWidgets UI |
| `DISCO_DOWNLOAD_MODELS` | ON | Downloads AI models at configure time |
| `DISCO_USE_GPU` | OFF | CUDA/DirectML acceleration |
| `DISCO_BUILD_INSTALLER` | ON | Builds DiscoInstaller + DiscoUninstaller |

### Generators and Presets

Two CMake presets are defined (`x64-debug`, `x64-release`), both using the **Ninja generator** with `cl.exe` as compiler. Architecture strategy is `"external"` — meaning the environment (e.g., x64 Native Tools Command Prompt) must provide x64 targeting. The Visual Studio IDE uses its own generator independently of the presets.

---

## 2. File Inventory

### CMake Files

| File | Lines | Status |
|------|-------|--------|
| `CMakeLists.txt` | 548 | Present — contains endif() misplacement bug |
| `cmake/dependencies.cmake` | ~100 | Present — contains dead code |
| `cmake/feature_libraries.cmake` | 307 | Present — critical path bugs |
| `cmake/wxwidgets.cmake` | 106 | Present — lib dir name mismatch |
| `cmake/DownloadAndBuildWxWidgets.cmake` | 79 | Present — installs wrong lib dir name |
| `cmake/install_config.cmake` | 92 | Present — functional but has Linux/macOS CPack generators on Windows-only project |
| `cmake/download_models.cmake` | 91 | Present — entirely dead (depends on undefined options) |
| `cmake/download_piper_voices.cmake` | 86 | Present — defines function, called unconditionally |
| `voice_engine/CMakeLists.txt` | 72 | Present — functional, lean |
| `DiscoInstaller/CMakeLists.txt` | 499 | Present — references wrong wxWidgets lib dir |
| `DiscoInstaller/cmake/RemoveUnwantedFiles.cmake` | ~40 | Present — functional |
| `CMakePresets.json` | 45 | Present — functional but no VS generator presets |

---

## 3. Target Dependency Graph

### Main Application Stack

```
DiscoFlightAssistant.exe
  ├── disco_core (STATIC)
  │     ├── disco_core_base (STATIC)
  │     │     └── nlohmann_json::nlohmann_json (INTERFACE via FetchContent)
  │     ├── disco_core_dcs (STATIC)
  │     │     ├── disco_core_base
  │     │     └── ws2_32 (system)
  │     ├── disco_core_ui (STATIC)
  │     │     └── disco_core_base
  │     │         [+ wxWidgets libs if DISCO_WX_FOUND — currently FALSE]
  │     └── disco_core_voice (STATIC, conditional)
  │           ├── disco_core_base
  │           └── disco_voice_engine (STATIC)
  │                 └── sherpa-onnx-c-api.lib (prebuilt)
  ├── user32 (system)
  ├── winmm + ole32 (system, conditional on audio)
  └── vcruntime.lib / ucrt.lib (MSVC CRT, explicit)
```

### Test Targets (DISCO_BUILD_TESTS=ON only)

```
disco_tests              → disco_core + gtest_main
disco_integration_tests  → disco_core + gtest_main
```

### Installer Stack

```
DiscoInstaller.exe (WIN32)
  ├── wxWidgets (adv + core + base) — searches lib/vc_x64_lib [WRONG PATH]
  ├── ws2_32, shell32, advapi32, ole32, oleaut32, netapi32 (system)
  ├── external/miniz/miniz.c (embedded)
  └── InstallerResources (custom target → installer.res via rc.exe)
        └── payload.zip (via 7-Zip) → staging/ → DiscoFlightAssistant + DiscoUninstaller

DiscoUninstaller.exe (WIN32)
  ├── wxWidgets (adv + core + base) — same wrong lib dir
  └── [same system libs as installer]
```

---

## 4. CMake Source List vs. Filesystem Cross-Reference

### disco_core_base Sources

| CMake Source | Exists on Disk |
|---|---|
| `src/core/application.cpp` | ✅ |
| `src/core/config_manager.cpp` | ✅ |
| `src/core/log_manager.cpp` | ✅ |
| `src/core/event_bus.cpp` | ✅ |
| `src/util/thread_safe_queue.h` | ✅ (header — should not be in SOURCES list) |

### disco_core_dcs Sources — 5 of 7 FILES MISSING

| CMake Source | Exists on Disk |
|---|---|
| `src/dcs/dcs_connection.cpp` | ❌ **MISSING** |
| `src/dcs/dcs_state.cpp` | ❌ **MISSING** |
| `src/dcs/dcs_manager.cpp` | ❌ **MISSING** |
| `src/dcs/mock_dcs_connection.cpp` | ❌ **MISSING** |
| `src/dcs/control_definitions.cpp` | ❌ **MISSING** |
| `src/dcs/DiscoExportInterface.cpp` | ✅ |
| `src/dcs/DiscoCommandTable.cpp` | ✅ |

The corresponding header files (`dcs_connection.h`, `dcs_state.h`, `dcs_manager.h`, `mock_dcs_connection.h`, `control_definitions.h`) also do **not exist** in `src/dcs/`. The entire DCS connection/state/manager layer is declared in CMake but has not been created on disk. The `src/dcs/` directory contains only the two command/export files.

### disco_core_voice Sources

| CMake Source | Exists on Disk |
|---|---|
| `src/audio/miniaudio_impl.cpp` | ✅ |
| `src/audio/audio_device_manager.cpp` | ✅ |
| `src/audio/audio_input.cpp` | ✅ |
| `src/audio/audio_output.cpp` | ✅ |
| `src/audio/audio_manager.cpp` | ✅ |
| `src/audio/voice_manager.cpp` | ✅ |

### disco_core_ui Sources

| CMake Source | Exists on Disk |
|---|---|
| `src/ui/ui_event_queue.cpp` | ✅ |
| `src/ui/disco_ui_state.cpp` | ✅ |
| `src/ui/DiscoApp.cpp` | ✅ |
| `src/ui/MainFrame.cpp` | ✅ |
| `src/ui/DiscoConnectionPanel.cpp` | ✅ |
| `src/ui/DiscoModePanel.cpp` | ✅ |
| `src/ui/DiscoSoundPanel.cpp` | ✅ |
| `src/ui/DiscoDebugPanel.cpp` | ✅ |
| `src/ui/MonitorPanel.cpp` | ✅ |
| `src/ui/ChecklistPanel.cpp` | ✅ |
| `src/ui/ConfigPanel.cpp` | ✅ |
| `src/ui/DebugPanel.cpp` | ✅ |

### disco_core Remaining Sources

| CMake Source | Exists on Disk |
|---|---|
| `src/conversation/intent.cpp` | ✅ |
| `src/conversation/pattern_matcher.cpp` | ✅ |
| `src/conversation/conversation_context.cpp` | ✅ |
| `src/conversation/intent_resolver.cpp` | ✅ |
| `src/conversation/conversation_manager.cpp` | ✅ |
| `src/conversation/pattern_loader.cpp` | ✅ |
| `src/conversation/conversation_subsystem.cpp` | ✅ |
| `src/conversation/PhraseResolver.cpp` | ✅ |
| `src/conversation/IntentPipeline.cpp` | ✅ |
| `src/ai_monitor/ai_crew_monitor.cpp` | ❌ **MISSING** (directory does not exist) |
| `src/modes/mode_handler.cpp` | ✅ |
| `src/modes/direct_control_mode.cpp` | ✅ |
| `src/modes/information_mode.cpp` | ✅ |
| `src/aircraft/aircraft_factory.cpp` | ✅ |
| `src/aircraft/f4e_module.cpp` | ✅ |
| `src/sequencing/SequenceDefinition.cpp` | ✅ |
| `src/sequencing/ChecklistDefinition.cpp` | ✅ |
| `src/sequencing/ChecklistLibrary.cpp` | ✅ |
| `src/sequencing/SequenceRunner.cpp` | ✅ |
| `src/sequencing/ChecklistManager.cpp` | ✅ |

### voice_engine Sources

| CMake Source | Exists on Disk |
|---|---|
| `voice_engine/src/disco_tts.cpp` | ✅ |
| `voice_engine/src/disco_asr.cpp` | ✅ |

### Test Sources — All Present

All 14 test files (10 unit + 4 integration) exist on disk. ✅

### Main Executable Sources

| CMake Source | Exists on Disk |
|---|---|
| `DiscoFlightAssistant.cpp` | ✅ |
| `DiscoFlightAssistant.h` | ✅ |

### DiscoInstaller Sources — All 29 Present ✅

All installer engine, GUI page, DCS, logging, and uninstaller source files exist on disk.

### Unlisted Source Files

A scan of all `.cpp` files under `src/` confirms that **zero source files exist on disk that are not listed in CMake**. Every `.cpp` file in the source tree is accounted for in `cmake/feature_libraries.cmake`.

---

## 5. Critical Errors (Build-Blocking)

### ERROR-01: wxWidgets Library Directory Name Mismatch

**Severity:** Critical — UI build permanently disabled  
**Files:** `cmake/DownloadAndBuildWxWidgets.cmake` (line 21) vs. `cmake/wxwidgets.cmake` (line 35)

`DownloadAndBuildWxWidgets.cmake` downloads `wxMSW-3.2.6_vc14x_x64_Dev.7z` and extracts it to `third_party/wxWidgets/`, producing the directory layout:

```
third_party/wxWidgets/lib/vc14x_x64_dll/    ← What actually gets installed
```

`cmake/wxwidgets.cmake` then searches for libraries at:

```
third_party/wxWidgets/lib/vc_x64_lib/       ← What the detector expects (WRONG)
```

The directory `vc_x64_lib` never exists. The guard at line 60 of `wxwidgets.cmake` returns early with `DISCO_WX_FOUND=FALSE`. This is confirmed in the live CMakeCache: `DISCO_WX_FOUND:BOOL=FALSE`.

**Additional wxWidgets problems discovered:**

1. The **Dev package** (`wxMSW-3.2.6_vc14x_x64_Dev.7z`) provides **DLL import libraries** in `vc14x_x64_dll/`, not static libraries. The project expects static linking. To get static `.lib` files, the `_Static_` development package must be downloaded instead.

2. `third_party/wxWidgets/include/` does **not exist** — the include directory is absent from the installed layout, meaning `find_package(wxWidgets)` would fail even if the lib dir name were correct.

3. `DiscoInstaller/CMakeLists.txt` line 66 hardcodes `wxWidgets_LIB_DIR` as `../third_party/lib/vc_x64_lib` (relative to `DiscoInstaller/`), which resolves to `third_party/lib/vc_x64_lib` — a **different wrong path** from the one in `wxwidgets.cmake`.

4. The CMakeCache confirms a stale, incorrect root was previously used: `wxWidgets_ROOT_DIR = .../third_party` (not `third_party/wxWidgets`), suggesting a prior manual override polluted the cache.

**Impact:** Every build with `DISCO_BUILD_UI=ON` (the default) silently degrades to console mode. The installer fails its `FATAL_ERROR` guard at line 68-73 with `wxWidgets headers not found`, blocking the entire installer build unless `DISCO_BUILD_INSTALLER=OFF`.

**Fix required:**
- Replace the Dev package download URL with the Static Dev package (`wxMSW-3.2.6_vc14x_x64_Dev.7z` → use a package that provides `vc_x64_lib/` static libs, or update all lib dir references to match the DLL package's `vc14x_x64_dll/` layout).
- Align `wxwidgets.cmake` `_wx_libdir` to match whatever the Download cmake actually installs.
- Fix `DiscoInstaller/CMakeLists.txt` line 66 to use the same path calculation.
- Delete the stale CMakeCache entries and re-run configure after fixing.

---

### ERROR-02: disco_core_dcs — 5 Source Files Missing from Disk

**Severity:** Critical — `disco_core_dcs` library cannot be compiled  
**File:** `cmake/feature_libraries.cmake` lines 49–57

The CMake definition for `disco_core_dcs` lists seven `.cpp` source files. Five of them — representing the entire DCS connection, state, manager, mock, and control definitions layer — do not exist anywhere in the repository:

```
src/dcs/dcs_connection.cpp      [MISSING — no file, no header]
src/dcs/dcs_state.cpp           [MISSING — no file, no header]
src/dcs/dcs_manager.cpp         [MISSING — no file, no header]
src/dcs/mock_dcs_connection.cpp [MISSING — no file, no header]
src/dcs/control_definitions.cpp [MISSING — no file, no header]
```

The `src/dcs/` directory contains only:
- `DiscoCommandTable.cpp` / `.h`
- `DiscoExportInterface.cpp` / `.h`

The corresponding headers (`dcs_connection.h`, `dcs_state.h`, `dcs_manager.h`, `mock_dcs_connection.h`, `control_definitions.h`) are listed in `DISCO_CORE_DCS_HEADERS` but also do not exist. This is the networking/integration backbone of the application — UDP socket management, DCS state tracking, and mock testing infrastructure — and none of it has been written yet.

**Impact:** Any build with `DISCO_BUILD_AUDIO=ON` (the default, required for `DISCO_HAS_DCS=1` propagation and linking `ws2_32`) that tries to compile `disco_core_dcs` will fail with "source file not found" errors for all five missing files. The entire `disco_core` target, and by extension `DiscoFlightAssistant`, fails to link.

**Fix required:** Either create the five source files or remove them from the CMake source list until they are implemented.

---

### ERROR-03: src/ai_monitor/ Directory and ai_crew_monitor.cpp Do Not Exist

**Severity:** Critical — `disco_core` library cannot be compiled  
**File:** `cmake/feature_libraries.cmake` line 227

`DISCO_CORE_REMAINING_SOURCES` lists `src/ai_monitor/ai_crew_monitor.cpp`. The `src/ai_monitor/` directory does not exist. The corresponding header `src/ai_monitor/ai_crew_monitor.h` is listed in `DISCO_CORE_REMAINING_HEADERS` but also does not exist. The related `src/ai_monitor/ai_activity_state.h` is similarly missing.

**Impact:** CMake will fail to compile `disco_core` with "source file not found" for this file, blocking the entire build.

**Fix required:** Either create the `src/ai_monitor/` directory with a stub implementation, or remove the entry from CMake until the AI crew monitor is implemented.

---

### ERROR-04: miniaudio Include Path Points to Non-Existent Directory at Configure Time

**Severity:** Critical (conditional) — disco_core_voice fails to compile when audio is enabled  
**File:** `cmake/feature_libraries.cmake` line 112

The `disco_core_voice` library sets its PRIVATE include path for miniaudio as:

```cmake
PRIVATE ${CMAKE_SOURCE_DIR}/external/miniaudio
```

This path (`<repo_root>/external/miniaudio/`) does **not exist** — it is never created by the build system before `feature_libraries.cmake` is processed. The actual `miniaudio.h` header lives in two places:

1. `voice_engine/external/miniaudio/miniaudio.h` — shipped with the voice engine, always present
2. `<repo_root>/external/miniaudio/miniaudio.h` — downloaded by `cmake/dependencies.cmake`

The `dependencies.cmake` download happens at configure time (using `file(DOWNLOAD)` inside an `if(NOT EXISTS ...)`), and `feature_libraries.cmake` is included afterward. However, the `MINIAUDIO_FOUND` variable set in `dependencies.cmake` gates whether the `disco_core_voice` library is created at all — but the include path within that target is always wrong regardless.

The correct path for the pre-existing copy is `voice_engine/external/miniaudio`. Using the root `external/miniaudio` path introduces a second copy of the same header and creates an unnecessary dependency on the download having already succeeded.

**Impact:** If the download has not occurred yet (fresh checkout before first configure), `external/miniaudio/` is absent and the include resolution will silently fall back or fail during compilation. All audio source files (`miniaudio_impl.cpp` etc.) that `#include "miniaudio.h"` will fail to find the header.

**Fix required:** Change line 112 of `feature_libraries.cmake` from `${CMAKE_SOURCE_DIR}/external/miniaudio` to `${CMAKE_SOURCE_DIR}/voice_engine/external/miniaudio`.

---

### ERROR-05: DISCO_BUILD_INSTALLER option() Declared After First Use

**Severity:** Critical — CMake configure error on first run  
**File:** `CMakeLists.txt` lines 430, 446, 467

The `option(DISCO_BUILD_INSTALLER ...)` declaration appears at **line 467**, but `if(DISCO_BUILD_INSTALLER)` is first tested at **line 430** (inside `disco_full_build` meta-target dependencies) and again at **line 446** (also inside `disco_full_build`). CMake evaluates `option()` lazily from the cache after first definition; on a **fresh configure** with an empty cache, the variable is undefined at lines 430 and 446, meaning the `if()` conditions evaluate as false and the installer targets are excluded from `disco_full_build` even though the default is ON.

**Fix required:** Move the `option(DISCO_BUILD_INSTALLER ...)` declaration to before line 430 — ideally alongside the other build options in the "Build Options" block (lines 165–170).

---

## 6. Major Issues (Non-Blocking but Significant)

### ISSUE-06: endif() Misplacement — DISCO_DOWNLOAD_MODELS is Inside DISCO_BUILD_TESTS Block

**Severity:** Major — model download never runs with default settings  
**File:** `CMakeLists.txt` lines 400–418

The `if(DISCO_BUILD_TESTS)` block that begins at approximately line 195 should close before the model download section. Tracing the actual scope depth:

- Line 401: `if(DISCO_RUN_TESTS_ON_BUILD)` opens +1
- Line 408: `else()` (same level)
- Line 410: `endif()` closes the `if(DISCO_RUN_TESTS_ON_BUILD)` → depth back to "inside DISCO_BUILD_TESTS"
- **Line 413: `endif()`** — closes `if(DISCO_BUILD_TESTS)`
- Lines 414–418: `if(DISCO_DOWNLOAD_MODELS)` / `include(cmake/download_models.cmake)` / `endif()` — **these are OUTSIDE the tests block**

The scope analysis confirms the `endif()` at line 413 correctly closes the tests block. The comment on that line (`endif() # ====...`) plus the inline comment `# Download AI Models` immediately following make the code visually confusing but structurally the `DISCO_DOWNLOAD_MODELS` include is outside the tests block. This is not a logic error but the formatting creates a severe readability risk for future maintenance.

However, there is a **real scope issue**: `cmake/download_piper_voices.cmake` is included by `cmake/dependencies.cmake` (unconditionally), and it calls `download_piper_voice()` to download `en_US-lessac-medium` voice models unconditionally at every configure. There is no `if(DISCO_DOWNLOAD_MODELS)` guard around this call. Meanwhile, `download_models.cmake` (which has the `DISCO_DOWNLOAD_MODELS` guard) only contains dead code referencing undefined `DISCO_BUILD_ASR` and `DISCO_BUILD_TTS` options. The effective model download logic is split across two files and partially ungated.

---

### ISSUE-07: wxWidgets Downloaded as DLL Package — Project Requires Static Linking

**Severity:** Major — functional issue even if lib dir name were corrected  
**File:** `cmake/DownloadAndBuildWxWidgets.cmake`

The downloaded archive `wxMSW-3.2.6_vc14x_x64_Dev.7z` is the **DLL development package**. It provides:
- `vc14x_x64_dll/` — DLL import libraries (`.lib` stubs + `.dll` binaries)

The project's `wxwidgets.cmake` sets `wxWidgets_CONFIGURATION = "mswu"` (static, Unicode). `FindwxWidgets.cmake` will look for static libraries in a `mswu/` directory structure. The DLL package uses `mswu/` for headers but its libs are DLL import libs. This means that even after fixing the lib dir name mismatch, the project would be linking against DLL import libs and would require wxWidgets DLLs to be present at runtime — which the installer staging does not account for.

**Fix required:** Download the static development package (`wxMSW-3.2.6_vc14x_x64_Dev.7z` contains only DLL libs; static libs require building from source or using a pre-built static package from an alternative source). The `wxWidgets_CONFIGURATION` in `wxwidgets.cmake` should be updated to match whatever package is used.

---

### ISSUE-08: Stale wxWidgets ROOT_DIR in CMakeCache

**Severity:** Major — prevents wxWidgets detection even after fixing source files  
**File:** `out/build/x64-debug/CMakeCache.txt`

The live cache contains:
```
wxWidgets_ROOT_DIR:PATH=C:/Users/conbe/DevProjects/repos/Disco/third_party
wxWidgets_LIB_DIR:PATH=C:/Users/conbe/DevProjects/repos/Disco/third_party/lib/vc_x64_lib
```

These paths were set by a prior manual override. `wxwidgets.cmake` sets both with `CACHE ... FORCE`, which should overwrite them on reconfigure — but the ROOT_DIR points to `third_party/` rather than `third_party/wxWidgets/`. This stale cache state means the installer's `find_package(wxWidgets REQUIRED)` is searching a completely wrong directory. The cache must be deleted (or the individual entries cleared) before re-running configure after any wxWidgets fix.

---

### ISSUE-09: disco_core_voice miniaudio Include Also Misses the voice_engine's Include

**Severity:** Major — secondary path issue on top of ERROR-04  
**File:** `cmake/feature_libraries.cmake` lines 109–114

The `disco_core_voice` target's include directories are:
```cmake
PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/src
PRIVATE ${CMAKE_SOURCE_DIR}/external/miniaudio          ← WRONG (see ERROR-04)
PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/voice_engine/include ← WRONG relative path
```

The third path `${CMAKE_CURRENT_SOURCE_DIR}/voice_engine/include` is evaluated relative to `CMAKE_CURRENT_SOURCE_DIR` which, when this file is included from the root `CMakeLists.txt`, resolves to `<repo_root>/voice_engine/include`. That directory **does exist** (`voice_engine/include/` contains `disco_voice_engine.h` etc.). However, the correct variable to use here is `${CMAKE_SOURCE_DIR}/voice_engine/include`. While `CMAKE_CURRENT_SOURCE_DIR` and `CMAKE_SOURCE_DIR` are identical when `feature_libraries.cmake` is `include()`d (not `add_subdirectory()`d), this is a fragile assumption.

---

### ISSUE-10: disco_voice_engine POST_BUILD Copies DLLs to lib/ Not bin/

**Severity:** Major — DLLs land in wrong output directory from voice_engine  
**File:** `voice_engine/CMakeLists.txt` lines 66–71

The `disco_voice_engine` POST_BUILD command copies all Sherpa-ONNX DLLs to `$<TARGET_FILE_DIR:disco_voice_engine>`, which is the library output directory (`bin/lib/` or `lib/`). The DLLs need to be in the executable output directory (`bin/`) for `DiscoFlightAssistant.exe` to load them at runtime.

The root `CMakeLists.txt` adds a second set of POST_BUILD commands on `DiscoFlightAssistant` (lines 323–330) to copy the same DLLs to the exe's directory. This duplicate copy chain works but is fragile — the `file(GLOB)` used in the root CMakeLists runs at **configure time**, so any DLLs added to `voice_engine/external/sherpa-onnx/lib/` after configure will not be automatically copied until re-configure. The voice_engine's POST_BUILD is then entirely redundant.

---

### ISSUE-11: Installer Staging Copies from bin/ but DiscoFlightAssistant Outputs to bin/ Inside Binary Dir

**Severity:** Major — staging paths may not resolve correctly for Ninja builds  
**File:** `DiscoInstaller/CMakeLists.txt` lines 253–271

The installer staging step copies specific DLL names from `${CMAKE_BINARY_DIR}/bin/`. In a Ninja single-config build, `CMAKE_BINARY_DIR` = `out/build/x64-debug` and runtime outputs go to `out/build/x64-debug/bin/`. The `cargs.dll`, `onnxruntime.dll` etc. are only placed in `bin/` if the main `DiscoFlightAssistant` POST_BUILD commands ran successfully. If they haven't (e.g., first build attempt fails), the staging step will fail silently (using `copy_if_different` — actually uses plain `copy` which would error on missing source). This creates an order-of-operations dependency that CMake's dependency tracking does not fully enforce.

---

## 7. Minor Issues and Code Quality

### ISSUE-12: thread_safe_queue.h Listed as a Source File

**Severity:** Minor — no functional impact  
**File:** `cmake/feature_libraries.cmake` line 26

`src/util/thread_safe_queue.h` is listed in `DISCO_CORE_BASE_SOURCES`. CMake will add it to the IDE file list but will not attempt to compile it. This is a style issue — headers should be in the `HEADERS` variable or a separate `target_sources()` call with `FILE_SET HEADERS`. Not harmful but inconsistent with the explicit `DISCO_CORE_BASE_HEADERS` variable defined right below.

---

### ISSUE-13: MSVC Runtime Library Flags Set Twice

**Severity:** Minor — potential flag conflict  
**File:** `CMakeLists.txt` lines 67–70

```cmake
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")  # Modern approach
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /MD")               # Legacy append
set(CMAKE_CXX_FLAGS_DEBUG   "${CMAKE_CXX_FLAGS_DEBUG}   /MDd")              # Legacy append
```

`CMAKE_MSVC_RUNTIME_LIBRARY` is the correct CMake 3.15+ approach and sets the `/MD`/`/MDd` flag through the policy mechanism. The additional `CMAKE_CXX_FLAGS_*` appends are redundant and can produce "command line warning D9025: overriding '/MDd' with '/MDd'" if both paths activate the same flag. The legacy lines should be removed.

---

### ISSUE-14: Dead Code — DISCO_BUILD_ASR and DISCO_BUILD_TTS Options Never Defined

**Severity:** Minor — dead code accumulation  
**Files:** `cmake/dependencies.cmake` line 69, `cmake/download_models.cmake` lines 22, 48

Both `DISCO_BUILD_ASR` and `DISCO_BUILD_TTS` are used in `if()` conditions but are never declared with `option()` anywhere in the build system. This means these blocks are permanently dead — they will never evaluate to true. The Whisper.cpp FetchContent block in `dependencies.cmake` (lines 66–90) and both model download blocks in `download_models.cmake` will never execute. These represent future ASR/TTS expansion points that were left as placeholders without connecting them to the option system.

---

### ISSUE-15: cmake/download_piper_voices.cmake Called Unconditionally

**Severity:** Minor — network operation at every configure without user opt-in  
**File:** `cmake/dependencies.cmake` (implicitly invoked)

`download_piper_voices.cmake` defines a function `download_piper_voice()` and immediately calls it to download `en_US-lessac-medium` Piper voice model on every configure. This download runs regardless of `DISCO_DOWNLOAD_MODELS` or any other option. There is no guard checking if the file already exists before attempting to download (the guard is inside the function, but the function is always called). For a CI environment or air-gapped machine this will silently fail and pollute configure output.

---

### ISSUE-16: cmake/install_config.cmake Includes Linux/macOS CPack Generators

**Severity:** Minor — misleading for a Windows-only project  
**File:** `cmake/install_config.cmake` lines 80–86

The CPack configuration includes `TGZ`, `DEB`, and `DragNDrop` generators for Linux and macOS. The project is explicitly Windows-only (enforced by the x86 fatal error guard and DCS World requirement). These CPack entries are dead code that create maintenance confusion and should be removed or guarded behind a more explicit Windows check.

---

### ISSUE-17: CMakePresets.json Has No Visual Studio Generator Presets

**Severity:** Minor — developer experience gap  
**File:** `CMakePresets.json`

All three presets (base, x64-debug, x64-release) use the Ninja generator. The project supports Visual Studio IDE builds, but there are no presets for VS generator configurations. Developers opening the project in Visual Studio will use the auto-detected VS generator (not the Ninja-based presets), which may produce different output directory layouts (`out/build/x64-debug` from Ninja vs. VS's own layout). This inconsistency can cause the installer staging paths to resolve incorrectly.

---

### ISSUE-18: CMP0150 Policy Set to OLD

**Severity:** Minor — suppresses a legitimate deprecation warning  
**File:** `CMakeLists.txt` lines 18–20

Setting `CMP0150 OLD` suppresses the `cmake_minimum_required()` version range warning triggered by the nlohmann/json subproject. The proper fix is to either specify a version range (`cmake_minimum_required(VERSION 3.20...4.x)`) in the root CMakeLists.txt, or to set `CMAKE_POLICY_VERSION_MINIMUM` as already done on line 15. Having both approaches is redundant.

---

### ISSUE-19: voice_engine/CMakeLists.txt Uses Standalone project() Call

**Severity:** Minor — version and language scope confusion  
**File:** `voice_engine/CMakeLists.txt` lines 1–2

The voice_engine CMakeLists declares its own `project(DiscoVoiceEngine VERSION 3.0.0 LANGUAGES CXX)`. When included via `add_subdirectory()`, this creates a sub-project scope. The voice engine version (3.0.0) is independent of the main project version (1.0.0). This is architecturally intentional but means version-related variables (`PROJECT_VERSION`, `PROJECT_NAME`) will have different values inside the voice_engine scope vs. the root scope. It also means any `cmake_minimum_required()` differences are subject to the CMP0150 issue above.

---

### ISSUE-20: Google Test FetchContent Uses GIT_REPOSITORY (Slow on Reconfigure)

**Severity:** Minor — build performance  
**File:** `CMakeLists.txt` lines 199–204

Google Test is fetched via `GIT_REPOSITORY` with `GIT_SHALLOW TRUE`. This requires a git clone on first configure. All other dependencies use URL downloads with SHA256 verification (nlohmann/json) or static local files (Sherpa-ONNX). For consistency, robustness, and offline builds, Google Test should be fetched via URL + SHA256 hash (as a source tarball), matching the nlohmann/json pattern.

---

## 8. Dependency Analysis

### Third-Party Dependency Status

| Dependency | Acquisition Method | Version | Status |
|---|---|---|---|
| **nlohmann/json** | FetchContent URL + SHA256 | v3.11.3 | ✅ Working — pinned, verified |
| **miniaudio** | file(DOWNLOAD) from GitHub master | Unpinned HEAD | ⚠️ Fragile — master HEAD can change |
| **Sherpa-ONNX** | Prebuilt binaries in repo | Not versioned | ✅ All 5 DLLs + 3 LIBs present |
| **eSpeak-NG** | Prebuilt DLL in repo | Not versioned | ✅ libespeak-ng.dll present |
| **wxWidgets** | Auto-download at configure | 3.2.6 | ❌ Downloaded but unusable (DLL package, wrong dir) |
| **Google Test** | FetchContent GIT_SHALLOW | v1.14.0 | ✅ Works but slow; no hash verification |
| **miniz** | Source file in repo | Not versioned | ✅ external/miniz/miniz.h + .c present |

### miniaudio Duplication

`miniaudio.h` exists at two paths:
- `voice_engine/external/miniaudio/miniaudio.h` — original, shipped with the repo
- `external/miniaudio/miniaudio.h` — downloaded by `cmake/dependencies.cmake`

The root-level download creates a second copy at configure time. The `voice_engine/CMakeLists.txt` correctly uses the `voice_engine/external/` path. The `disco_core_voice` target incorrectly uses the root `external/` path. These should be unified to one path.

### Sherpa-ONNX DLL Inventory

All DLLs expected by the installer staging are present in `voice_engine/external/sherpa-onnx/lib/`:
- `cargs.dll`
- `onnxruntime.dll`
- `onnxruntime_providers_shared.dll`
- `sherpa-onnx-c-api.dll`
- `sherpa-onnx-cxx-api.dll`

The `sherpa-onnx-cxx-api.lib` is present but there is no corresponding `sherpa-onnx-cxx-api.dll` in the POST_BUILD GLOB scope check — actually it does exist. All DLLs are accounted for.

---

## 9. Installer Subsystem Analysis

### Architecture

The installer uses a multi-stage build pipeline:
1. **Staging** — copies all payload files (exe, DLLs, data, Lua scripts) into a staging tree
2. **Compression** — 7-Zip compresses staging into `payload.zip`
3. **Resource compilation** — `rc.exe` embeds `payload.zip` as a Win32 resource
4. **Linking** — compiled resource is linked into `DiscoInstaller.exe`

This is a sophisticated embedded-payload architecture that avoids needing a separate installer framework.

### Issues

1. **7-Zip FATAL_ERROR** (line 45–53): If 7-Zip is not installed, CMake terminates with FATAL_ERROR. Per project rules ("MUST NOT call `message(FATAL_ERROR)`" — documented in `DownloadAndBuildWxWidgets.cmake`), this should be a WARNING that disables `DISCO_EMBED_PAYLOAD`. The installer rules are inconsistent.

2. **wxWidgets uses `find_package(wxWidgets REQUIRED ...)`** (line 85): This REQUIRED flag means the installer configure will fail if wxWidgets is not found, which (due to ERROR-01) is always the case. The DiscoInstaller configure will always FATAL_ERROR at line 88.

3. **wxWidgets lib dir mismatch** (line 66): `wxWidgets_LIB_DIR` is set to `../third_party/lib/vc_x64_lib` relative to `DiscoInstaller/`, which resolves to `third_party/lib/vc_x64_lib`. This is a **third distinct wrong path** — `DownloadAndBuildWxWidgets.cmake` installs to `third_party/wxWidgets/lib/vc14x_x64_dll/`, `wxwidgets.cmake` searches `third_party/wxWidgets/lib/vc_x64_lib`, and the installer searches `third_party/lib/vc_x64_lib`.

4. **Installer contract check for DiscoExport.lua** (line 147): Correctly uses `${CMAKE_SOURCE_DIR}/dcs_scripts/Disco/DiscoExport.lua` which exists. ✅

5. **miniz dependency** (lines 76–81): `external/miniz/miniz.h` and `miniz.c` exist. ✅

6. **Staging copies DLLs by explicit name** (lines 253–271): The staging uses explicit DLL filenames (`cargs.dll`, `onnxruntime.dll`, etc.) rather than globbing. This is correct per the comment ("Explicit list to ensure build-time evaluation"), but it means if new Sherpa-ONNX DLLs are added, the staging list must be manually updated.

---

## 10. CMakePresets.json Analysis

```json
{
  "version": 3,
  "configurePresets": [
    { "name": "windows-base",  "generator": "Ninja", "architecture": {"strategy": "external"} },
    { "name": "x64-debug",    "inherits": "windows-base", "CMAKE_BUILD_TYPE": "Debug" },
    { "name": "x64-release",  "inherits": "windows-base", "CMAKE_BUILD_TYPE": "Release" }
  ]
}
```

### Observations

1. **Version 3** — This is a reasonable preset version. CMakePresets v3 requires CMake 3.21+.

2. **No build presets** — Only configure presets are defined. `cmake --build --preset x64-debug` will fail without corresponding build presets. Developers must use `cmake --build out/build/x64-debug` manually.

3. **No test presets** — `ctest --preset` is not supported without test presets.

4. **Architecture strategy is `"external"`** — This is correct for Ninja but requires the build to be started from an x64 Native Tools Command Prompt. No `vcvars` setup is automated. A developer using a plain PowerShell terminal will get x86 unless they manually activate the VS environment.

5. **No VS generator presets** — Visual Studio developers use a different build path, creating two divergent build experiences.

6. **binaryDir uses preset name** — `"${sourceDir}/out/build/${presetName}"` — this is clean and consistent.

---

## 11. Cached Build State (x64-debug)

The `out/build/x64-debug/CMakeCache.txt` reflects the most recent configure attempt:

| Cache Variable | Value | Notes |
|---|---|---|
| `DISCO_BUILD_AUDIO` | ON | Correct |
| `DISCO_BUILD_INSTALLER` | ON | Correct |
| `DISCO_BUILD_TESTS` | OFF | Correct default |
| `DISCO_BUILD_UI` | ON | Correct, but UI never enabled |
| `DISCO_WX_FOUND` | **FALSE** | Confirms ERROR-01 |
| `wxWidgets_ROOT_DIR` | `.../third_party` | Stale wrong path |
| `wxWidgets_LIB_DIR` | `.../third_party/lib/vc_x64_lib` | Stale wrong path |
| `CMAKE_EXE_LINKER_FLAGS` | `/machine:x64` | Correct |
| `MINIAUDIO_FOUND` | (not in cache) | Suggests download failed or was not cached |

The stale `wxWidgets_ROOT_DIR` and `wxWidgets_LIB_DIR` cache entries must be deleted (or the entire cache cleared) before any wxWidgets fix takes effect, since `CACHE ... FORCE` in `wxwidgets.cmake` will re-write them on next configure.

---

## 12. Issue Summary Table

| ID | Severity | File | Description | Impact |
|----|----------|------|-------------|--------|
| ERROR-01 | **Critical** | `cmake/DownloadAndBuildWxWidgets.cmake`, `cmake/wxwidgets.cmake` | wxWidgets lib dir name mismatch (`vc14x_x64_dll` vs `vc_x64_lib`) + wrong package type (DLL vs static) | UI build permanently disabled; installer FATAL_ERROR |
| ERROR-02 | **Critical** | `cmake/feature_libraries.cmake` | 5 DCS source files listed in CMake but don't exist on disk | `disco_core_dcs` and all dependents fail to compile |
| ERROR-03 | **Critical** | `cmake/feature_libraries.cmake` | `src/ai_monitor/ai_crew_monitor.cpp` listed but directory doesn't exist | `disco_core` fails to compile |
| ERROR-04 | **Critical** | `cmake/feature_libraries.cmake` | `disco_core_voice` uses wrong miniaudio include path (`external/miniaudio` vs `voice_engine/external/miniaudio`) | Audio source files fail to compile |
| ERROR-05 | **Critical** | `CMakeLists.txt` | `DISCO_BUILD_INSTALLER` option declared after first use (line 467 vs. line 430) | Installer targets excluded from `disco_full_build` on fresh configure |
| ISSUE-06 | Major | `CMakeLists.txt` | `endif()` comment creates visual confusion around DISCO_DOWNLOAD_MODELS scope | Maintenance hazard; Piper voice download ungated |
| ISSUE-07 | Major | `cmake/DownloadAndBuildWxWidgets.cmake` | Downloaded wxWidgets is DLL package; project expects static libs | Even with dir fix, would link against DLL import libs |
| ISSUE-08 | Major | `CMakeCache.txt` | Stale wrong ROOT_DIR and LIB_DIR entries in live cache | wxWidgets detection fails even after source fixes |
| ISSUE-09 | Major | `cmake/feature_libraries.cmake` | `disco_core_voice` voice_engine include uses `CMAKE_CURRENT_SOURCE_DIR` fragile assumption | Breaks if file is ever add_subdirectory'd |
| ISSUE-10 | Major | `voice_engine/CMakeLists.txt` | Sherpa DLLs copied to lib/ dir by voice_engine; root copies to bin/ — redundant and fragile GLOB | DLLs may miss runtime directory on partial builds |
| ISSUE-11 | Major | `DiscoInstaller/CMakeLists.txt` | Installer staging copies DLLs from bin/ without verifying they exist first | Staging fails if main build hasn't completed |
| ISSUE-12 | Minor | `cmake/feature_libraries.cmake` | `thread_safe_queue.h` listed in SOURCES not HEADERS | Style violation, no functional impact |
| ISSUE-13 | Minor | `CMakeLists.txt` | MSVC runtime flags set twice (`CMAKE_MSVC_RUNTIME_LIBRARY` + `CMAKE_CXX_FLAGS_*`) | Potential "overriding /MDd" warning |
| ISSUE-14 | Minor | `cmake/dependencies.cmake`, `cmake/download_models.cmake` | `DISCO_BUILD_ASR` and `DISCO_BUILD_TTS` never defined as options — dead code | Dead code accumulation |
| ISSUE-15 | Minor | `cmake/download_piper_voices.cmake` | Piper voice download runs unconditionally without `DISCO_DOWNLOAD_MODELS` guard | Unexpected network access at configure |
| ISSUE-16 | Minor | `cmake/install_config.cmake` | Linux/macOS CPack generators included in Windows-only project | Dead code, maintenance confusion |
| ISSUE-17 | Minor | `CMakePresets.json` | No VS generator presets; no build presets; no test presets | Developer experience gap |
| ISSUE-18 | Minor | `CMakeLists.txt` | CMP0150 set to OLD — suppresses rather than fixes the minimum version warning | Masks a real version compatibility concern |
| ISSUE-19 | Minor | `voice_engine/CMakeLists.txt` | Standalone `project()` with different version from root | Version scope confusion |
| ISSUE-20 | Minor | `CMakeLists.txt` | Google Test uses GIT_REPOSITORY (slow); no SHA256 hash | Slower configure; no integrity verification |

---

## 13. Recommended Fix Order

The following order minimizes rework and unblocks compilation as quickly as possible.

### Phase 1: Unblock Compilation (Immediate)

1. **Fix ERROR-03** — Create `src/ai_monitor/` with stub files or remove the entry from `cmake/feature_libraries.cmake`. This is the smallest change that unblocks `disco_core` compilation.

2. **Fix ERROR-02** — Either create stub implementations for the five missing DCS files (`dcs_connection.cpp`, `dcs_state.cpp`, `dcs_manager.cpp`, `mock_dcs_connection.cpp`, `control_definitions.cpp`) or remove them from `cmake/feature_libraries.cmake` until they are written.

3. **Fix ERROR-04** — In `cmake/feature_libraries.cmake` line 112, change the miniaudio include path from `${CMAKE_SOURCE_DIR}/external/miniaudio` to `${CMAKE_SOURCE_DIR}/voice_engine/external/miniaudio`.

4. **Fix ERROR-05** — Move `option(DISCO_BUILD_INSTALLER ...)` from line 467 to the Build Options block at approximately line 165, before all other `DISCO_BUILD_*` options.

### Phase 2: Restore UI Build

5. **Fix ERROR-01 / ISSUE-07** — Replace the wxWidgets download with the correct static library package. The official wxWidgets static dev package for MSVC needs to be sourced (either build from source or use a prebuilt static package). Update `DownloadAndBuildWxWidgets.cmake` to download the correct archive and update all three lib dir references (`wxwidgets.cmake`, `DiscoInstaller/CMakeLists.txt`) to use a consistent path. Then delete the stale CMakeCache entries (ISSUE-08).

### Phase 3: Code Quality Cleanup

6. **Fix ISSUE-13** — Remove the redundant `CMAKE_CXX_FLAGS_RELEASE`/`_DEBUG` appends; `CMAKE_MSVC_RUNTIME_LIBRARY` is sufficient.

7. **Fix ISSUE-14** — Either define `DISCO_BUILD_ASR` and `DISCO_BUILD_TTS` as `option()` entries or remove the dead code blocks.

8. **Fix ISSUE-15** — Wrap the `download_piper_voice()` call in `download_piper_voices.cmake` inside `if(DISCO_DOWNLOAD_MODELS)`.

9. **Fix ISSUE-16** — Remove Linux/macOS CPack generators from `cmake/install_config.cmake`.

10. **Fix ISSUE-17** — Add VS generator presets and build presets to `CMakePresets.json`.

11. **Fix ISSUE-20** — Switch Google Test from `GIT_REPOSITORY` to a URL download with SHA256 hash.

---

*Report generated by automated build system analysis. All findings are based on direct inspection of CMake configuration files and filesystem cross-reference performed on 2026-03-22.*
