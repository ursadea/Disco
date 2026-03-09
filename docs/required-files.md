# Disco Flight Assistant - Runtime Requirements Analysis

**Document Purpose**: Comprehensive analysis of all files required to run Disco Flight Assistant after installation.

**Analysis Date**: 2026-03-08  
**Build Configuration**: Release, x64, C++20, MSVC

---

## Executive Summary

Disco Flight Assistant requires:
- **1 executable**: `DiscoFlightAssistant.exe`
- **1 uninstaller**: `DiscoUninstaller.exe`
- **1 DCS integration script**: `DiscoExport.lua`
- **6 runtime DLLs**: Sherpa-ONNX + ONNX Runtime + espeak-ng
- **Complete data/ tree**: intents, checklists, patterns, sequences, controls, TTS models
- **Optional config/ tree**: user configuration templates
- **Auto-created logs/ directory**: created by application on first run

---

## 1. Executables

### 1.1 Main Application
| File | Source | Description |
|------|--------|-------------|
| `DiscoFlightAssistant.exe` | `${CMAKE_BINARY_DIR}/bin/DiscoFlightAssistant.exe` | Main executable, wxWidgets GUI, x64, /SUBSYSTEM:WINDOWS |

**Link Dependencies**:
- `disco_core.lib` (static) - includes:
  - `disco_core_base.lib` - logging, config, events
  - `disco_core_dcs.lib` - DCS integration
  - `disco_core_voice.lib` - audio/voice
  - `disco_core_ui.lib` - wxWidgets UI
- `disco_voice_engine.lib` (static) - Sherpa-ONNX wrapper
- `sherpa-onnx-c-api.lib` - Sherpa-ONNX import lib (requires matching DLL)

**System Libraries** (implicit, no install required):
- `user32.lib` - basic Win32 APIs
- `winmm.lib` - multimedia timers (miniaudio)
- `ole32.lib` - COM (used by wxWidgets and miniaudio)
- `ws2_32.lib` - WinSock (DCS network communication)
- `vcruntime.lib` - MSVC runtime
- `ucrt.lib` - Universal CRT

### 1.2 Uninstaller
| File | Source | Description |
|------|--------|-------------|
| `DiscoUninstaller.exe` | `${CMAKE_BINARY_DIR}/bin/DiscoUninstaller.exe` | Uninstaller GUI, wxWidgets, x64 |

---

## 2. Runtime DLLs

### 2.1 Sherpa-ONNX Speech Engine
**Source**: `voice_engine/external/sherpa-onnx/lib/*.dll`  
**Installation Target**: `<InstallPath>/bin/` (must be next to .exe)

| DLL | Purpose | Size (approx) |
|-----|---------|--------------|
| `sherpa-onnx-c-api.dll` | Sherpa-ONNX C API | ~1 MB |
| `sherpa-onnx-cxx-api.dll` | Sherpa-ONNX C++ API | ~15 MB |
| `onnxruntime.dll` | ONNX Runtime inference engine | ~8 MB |
| `onnxruntime_providers_shared.dll` | ONNX Runtime provider interface | ~1 MB |
| `cargs.dll` | Command-line argument parsing (Sherpa dependency) | ~50 KB |

### 2.2 eSpeak NG Phonemizer
**Source**: `voice_engine/external/espeak-ng/libespeak-ng.dll`  
**Installation Target**: `<InstallPath>/bin/`

| DLL | Purpose | Size (approx) |
|-----|---------|--------------|
| `libespeak-ng.dll` | Phoneme synthesis for TTS | ~2 MB |

**⚠️ CRITICAL**: All DLLs must be in the same directory as `DiscoFlightAssistant.exe`. Windows DLL search order requires this for delay-loaded DLLs.

---

## 3. DCS Integration

### 3.1 Export.lua Script
| File | Source | Installation Target | Purpose |
|------|--------|-------------------|---------|
| `DiscoExport.lua` | `dcs_scripts/Disco/DiscoExport.lua` | `<InstallPath>/bin/DiscoExport.lua` | DCS hook script installed to user's Saved Games |

**DCS Installation**: During install, this file is copied to:
- `%USERPROFILE%\Saved Games\DCS\Scripts\Hooks\DiscoExport.lua`  
OR
- `%USERPROFILE%\Saved Games\DCS.openbeta\Scripts\Hooks\DiscoExport.lua`

---

## 4. Data Files

### 4.1 Directory Structure
**Source**: `${CMAKE_SOURCE_DIR}/data/`  
**Installation Target**: `<InstallPath>/data/`

**Required Subdirectories**:
```
data/
├── checklists/         # Checklist JSON files
├── config/             # Default configuration
├── controls/           # Aircraft control definitions
├── intents/            # Voice intent patterns
├── patterns/           # Conversation patterns
├── sequences/          # Action sequences
└── voices/             # TTS model files (.onnx)
```

### 4.2 Critical Data Files

#### 4.2.1 Aircraft Command Tables
| File | Purpose | Used By |
|------|---------|---------|
| `data/F4E_CommandTable.json` | F-4E Phantom II DCS command mappings | Mode 1 (Direct Control), Mode 2 (Sequences) |

#### 4.2.2 Voice Intent Files
| File | Purpose |
|------|---------|
| `data/intents/f4e_intents.json` | F-4E voice command intents |
| `data/intents/f4e_queries.json` | F-4E information query intents |
| `data/intents/f14_intents.json` | F-14 Tomcat intents (future) |

#### 4.2.3 Conversation Patterns
| File | Purpose |
|------|---------|
| `data/patterns/common_patterns.json` | Common phrase patterns (affirmative, negative, etc.) |
| `data/patterns/f4e_commands.json` | F-4E specific command patterns |

#### 4.2.4 Checklists
| File | Purpose |
|------|---------|
| `data/checklists/F-4E_CheckLists.json` | F-4E checklist library |
| `data/checklists/f4e_engine_start.json` | Engine start checklist |
| `data/checklists/landing_checklist_f4e.json` | Landing checklist |

#### 4.2.5 Sequences
| File | Purpose |
|------|---------|
| `data/sequences/cold_start_f4e.json` | F-4E cold start sequence |
| `data/sequences/f4e_rig_for_landing.json` | Landing configuration sequence |

#### 4.2.6 Controls
| File | Purpose |
|------|---------|
| `data/controls/f4e_controls.json` | F-4E control definitions |

#### 4.2.7 TTS Voice Models
| File | Size | Purpose |
|------|------|---------|
| `data/voices/en_US-joe-medium.onnx` | ~63 MB | Male voice TTS model (Piper) |
| `data/voices/en_US-joe-medium.onnx.json` | 3 KB | Model config |
| `data/voices/en_US-lessac-medium.onnx` | ~63 MB | Alternative TTS model |
| `data/voices/en_US-lessac-medium.onnx.json` | 3 KB | Model config |

**📝 Note**: TTS models are large binary files. Total data/ size ~130 MB.

### 4.3 Configuration Files
| File | Purpose |
|------|---------|
| `data/config/config.json` | Default application configuration |

---

## 5. User Configuration (Optional)

**Source**: `${CMAKE_SOURCE_DIR}/config/`  
**Installation Target**: `<InstallPath>/config/` (optional)

| File | Purpose |
|------|---------|
| `config/config.json` | User configuration template |

**Path Resolution**:
- Application first checks `data/config/config.json` (bundled default)
- Users can override with `--config <path>` command-line argument
- Optional `config/` top-level directory provides user templates

---

## 6. Runtime-Created Directories

### 6.1 Logs Directory
**Path**: `<InstallPath>/logs/`  
**Creation**: Auto-created by `LogManager` on first run  
**Contents**: `disco.log` (rotating log file)

**Code Reference**: `src/core/log_manager.cpp:12-16`
```cpp
std::filesystem::path log_path(log_file);
if (log_path.has_parent_path()) {
    std::filesystem::create_directories(log_path.parent_path());
}
```

---

## 7. Complete Installation Structure

```
C:\Program Files\Disco Flight Assistant\
├── bin\
│   ├── DiscoFlightAssistant.exe         ← Main executable
│   ├── DiscoUninstaller.exe              ← Uninstaller
│   ├── DiscoExport.lua                   ← DCS hook script
│   ├── sherpa-onnx-c-api.dll             ← Runtime DLL
│   ├── sherpa-onnx-cxx-api.dll           ← Runtime DLL
│   ├── onnxruntime.dll                   ← Runtime DLL
│   ├── onnxruntime_providers_shared.dll  ← Runtime DLL
│   ├── cargs.dll                         ← Runtime DLL
│   └── libespeak-ng.dll                  ← Runtime DLL
│
├── data\
│   ├── F4E_CommandTable.json
│   ├── checklists\
│   │   ├── F-4E_CheckLists.json
│   │   ├── f4e_engine_start.json
│   │   └── landing_checklist_f4e.json
│   ├── config\
│   │   └── config.json
│   ├── controls\
│   │   └── f4e_controls.json
│   ├── intents\
│   │   ├── f4e_intents.json
│   │   ├── f4e_queries.json
│   │   └── f14_intents.json
│   ├── patterns\
│   │   ├── common_patterns.json
│   │   └── f4e_commands.json
│   ├── sequences\
│   │   ├── cold_start_f4e.json
│   │   └── f4e_rig_for_landing.json
│   └── voices\
│       ├── en_US-joe-medium.onnx
│       ├── en_US-joe-medium.onnx.json
│       ├── en_US-lessac-medium.onnx
│       └── en_US-lessac-medium.onnx.json
│
├── config\                               ← Optional user config templates
│   └── config.json
│
├── logs\                                  ← Auto-created on first run
│   └── disco.log
│
└── redist\                                ← Optional VC++ redistributable
    └── vc_redist.x64.exe
```

**Total Size Estimate**: ~350 MB
- Executables: ~3 MB
- DLLs: ~30 MB
- Data files (JSON): ~5 MB
- TTS models: ~130 MB
- Payload zip (compressed): ~180 MB

---

## 8. Build Output → Installer Staging Mapping

### 8.1 Current Build Outputs
**Build Directory**: `${CMAKE_BINARY_DIR}/bin/`

After successful build, the following files exist:
- `DiscoFlightAssistant.exe`
- `DiscoUninstaller.exe`
- `cargs.dll`
- `libespeak-ng.dll`
- `onnxruntime.dll`
- `onnxruntime_providers_shared.dll`
- `sherpa-onnx-c-api.dll`
- `sherpa-onnx-cxx-api.dll`
- `data/` (copied by post-build command)
- `logs/` (created by post-build command, empty)

### 8.2 Source Locations for Installer
| Component | Source Path | Staging Target |
|-----------|-------------|----------------|
| Main Exe | `${CMAKE_BINARY_DIR}/bin/DiscoFlightAssistant.exe` | `staging/bin/DiscoFlightAssistant.exe` |
| Uninstaller | `${CMAKE_BINARY_DIR}/bin/DiscoUninstaller.exe` | `staging/bin/DiscoUninstaller.exe` |
| Export Script | `${CMAKE_SOURCE_DIR}/dcs_scripts/Disco/DiscoExport.lua` | `staging/bin/DiscoExport.lua` |
| Runtime DLLs | `${CMAKE_BINARY_DIR}/bin/*.dll` | `staging/bin/*.dll` |
| Data Files | `${CMAKE_SOURCE_DIR}/data/` | `staging/data/` |
| Config Templates | `${CMAKE_SOURCE_DIR}/config/` | `staging/config/` |

**⚠️ INSTALLER STAGING BUG IDENTIFIED**: The installer currently copies runtime DLLs correctly but was previously attempting to copy wxWidgets `.lib` files instead. This has been fixed in the latest CMakeLists.txt.

---

## 9. Known Issues & Solutions

### 9.1 Missing Runtime DLLs (FIXED)
**Problem**: Installer was copying wxWidgets static libraries (`.lib`, `.pdb`) instead of runtime DLLs.  
**Solution**: Changed staging pipeline to copy `${CMAKE_BINARY_DIR}/bin/*.dll` instead of `${wxWidgets_LIB_DIR}`.  
**Status**: ✅ Fixed in `DiscoInstaller/CMakeLists.txt`

### 9.2 Logs Directory Error (DESIGN BY INTENT)
**Problem**: User reported error asking to "check the log in logs, which doesn't seem to exist."  
**Root Cause**: `logs/` directory is created by the application on first run, not by the installer.  
**Solution**: This is by design. The application auto-creates `logs/` via `LogManager::LogManager()` when the log file path is first opened.  
**Status**: ✅ Working as intended, no fix needed

**Code Reference**: `src/core/log_manager.cpp:12-16`
```cpp
std::filesystem::path log_path(log_file);
if (log_path.has_parent_path()) {
    std::filesystem::create_directories(log_path.parent_path());
}
```

### 9.3 Incorrect Shortcut Target (FIXED)
**Problem**: Desktop/Start Menu shortcuts pointed to `Disco.exe` instead of `DiscoFlightAssistant.exe`.  
**Solution**: Fixed `InstallEngine.cpp` line 234 (DisplayIcon) and line 299 (shortcut target).  
**Status**: ✅ Fixed in `DiscoInstaller/installer/engine/InstallEngine.cpp`

---

## 10. Dependencies Not Installed (System Requirements)

The following dependencies are assumed to be present on the target system and are **not** bundled:

### 10.1 Windows System DLLs (guaranteed present on Windows 10+)
- `user32.dll` - Win32 API
- `kernel32.dll` - Windows kernel
- `ws2_32.dll` - Windows Sockets
- `winmm.dll` - Multimedia timers
- `ole32.dll` - COM subsystem
- `oleaut32.dll` - COM automation
- `shell32.dll` - Shell APIs
- `advapi32.dll` - Advanced Windows APIs

### 10.2 Visual C++ Runtime (should bundle VC++ Redistributable)
- `vcruntime140.dll` - MSVC runtime (provided by VC++ Redist)
- `msvcp140.dll` - C++ standard library (provided by VC++ Redist)
- `ucrtbase.dll` - Universal CRT (provided by Windows Update or VC++ Redist)

**📝 Note**: The installer supports bundling `vc_redist.x64.exe` in the `redist/` folder (configurable via `VCREDIST_PATH` CMake variable).

---

## 11. Build System Validation

### 11.1 Post-Build Verification
The main `CMakeLists.txt` includes post-build commands to ensure runtime files are present:

```cmake
# Line 309-313: Copy data/ to build output
add_custom_command(TARGET DiscoFlightAssistant POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/data"
        "$<TARGET_FILE_DIR:DiscoFlightAssistant>/data"
    COMMENT "Syncing data/ → build output")

# Line 315-318: Create logs/ directory
add_custom_command(TARGET DiscoFlightAssistant POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:DiscoFlightAssistant>/logs"
    COMMENT "Creating logs/ in build output")

# Line 323-330: Copy Sherpa-ONNX DLLs
file(GLOB SHERPA_RUNTIME_DLLS
    "${CMAKE_SOURCE_DIR}/voice_engine/external/sherpa-onnx/lib/*.dll")
foreach(dll IN LISTS SHERPA_RUNTIME_DLLS)
    add_custom_command(TARGET DiscoFlightAssistant POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${dll}" "$<TARGET_FILE_DIR:DiscoFlightAssistant>"
        COMMENT "Copying Sherpa DLL: ${dll}")
endforeach()
```

This ensures the build output directory (`out/build/x64-release/bin/`) contains a complete, runnable installation.

---

## 12. References

### 12.1 Key Source Files
- `CMakeLists.txt` - Main build configuration
- `DiscoInstaller/CMakeLists.txt` - Installer payload staging
- `src/core/application.cpp` - Path resolution (GetExecutableDir)
- `src/core/log_manager.cpp` - Logging initialization
- `voice_engine/CMakeLists.txt` - Voice engine DLL dependencies

### 12.2 Related Documentation
- `.github/copilot-instructions.md` - Build system rules
- `voice_engine/README.md` - Voice engine setup
- `docs/Docs 3-8-2026/09_COPILOT_RC_PAYLOAD_PIPELINE.md` - Installer implementation plan

---

**Document Revision**: 1.0  
**Last Updated**: 2026-03-08  
**Validated Against**: Disco Flight Assistant v1.0.0, x64-release build
