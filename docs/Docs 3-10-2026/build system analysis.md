# Disco Build System Analysis

## Executive Summary

The Disco Flight Assistant project uses **CMake** as its primary build system, with a sophisticated multi-layered architecture that supports:
- Cross-platform configuration via presets
- Automatic dependency management and downloading
- Modular feature library design
- Integrated testing framework (Google Test)
- Installer/uninstaller generation
- Package creation for distribution

---

## 1. Build System Overview

### Primary Tool: CMake 3.20+

The project requires **CMake version 3.20 or higher**, as specified in [`CMakeLists.txt`](CMakeLists.txt:6):

```cmake
cmake_minimum_required(VERSION 3.20)
```

### Project Configuration
- **Project Name**: `DiscoFlightAssistant`
- **Version**: 1.0.0
- **Language**: C++ (C++20 standard required)
- **Target Platform**: Windows x64 only (DCS World requirement)

---

## 2. Build Presets Architecture

### CMakePresets.json Structure

The project uses **CMake presets** for standardized build configurations, defined in [`CMakePresets.json`](CMakePresets.json):

#### Base Configuration (`windows-base`)
- **Generator**: Ninja (command-line) or Visual Studio IDE
- **Architecture**: x64 (external strategy - set by environment)
- **Toolset**: host=x64
- **Binary Directory**: `${sourceDir}/out/build/${presetName}`
- **Install Directory**: `${sourceDir}/out/install/${presetName}`
- **Compilers**: MSVC `cl.exe` for both C and C++

#### Available Presets
| Preset Name | Display Name | Build Type |
|-------------|--------------|------------|
| `x64-debug` | x64 Debug | Debug |
| `x64-release` | x64 Release | Release |

### Usage Examples

```bash
# Configure with preset
cmake --preset x64-release

# Build using preset binary directory
cmake --build out/build/x64-release

# Build specific configuration
cmake --build out/build/x64-release --config Release
```

---

## 3. Dependency Management System

### Automatic Dependency Resolution

The build system uses **FetchContent** from CMake's Standard Library to automatically download and configure dependencies.

#### Managed Dependencies

| Dependency | Type | Purpose | Download Source |
|------------|------|---------|----------------|
| `nlohmann/json` | Header-only | JSON parsing | GitHub Releases v3.11.3 |
| `miniaudio` | Header-only | Audio processing | GitHub (auto-download) |
| `wxWidgets` | Static libraries | UI framework | Prebuilt binaries (v3.2.6) |
| `Sherpa-ONNX` | Static library | Voice engine (TTS/ASR) | External submodule |
| `ONNX Runtime` | Static/Dynamic | ONNX inference | External submodule |
| `espeak-ng` | Static library | Speech synthesis fallback | External submodule |

### Dependency Download Mechanism

#### nlohmann/json ([`cmake/dependencies.cmake`](cmake/dependencies.cmake:18-28))
```cmake
FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
)
```

#### wxWidgets ([`cmake/DownloadAndBuildWxWidgets.cmake`](cmake/DownloadAndBuildWxWidgets.cmake:25-52))
The system automatically downloads prebuilt binaries:
- **Source**: [wxWidgets GitHub Releases](https://github.com/wxWidgets/wxWidgets/releases)
- **Package**: `wxMSW-3.2.6_vc14x_x64_Dev.7z`
- **Location**: `${CMAKE_SOURCE_DIR}/third_party/wxWidgets/`

#### miniaudio ([`cmake/dependencies.cmake`](cmake/dependencies.cmake:40-56))
Auto-downloads the header file if not present:
```cmake
file(DOWNLOAD
    "https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h"
    ${MINIAUDIO_HEADER}
    SHOW_PROGRESS
    STATUS DOWNLOAD_STATUS
    TIMEOUT 60
)
```

---

## 4. Feature Library Architecture (Phase B Refactoring)

### Modular Library Design

The build system implements a **feature library split** that allows consumers to link only the features they need:

#### Library Hierarchy

```
disco_core (unified - backward compatibility)
├── disco_core_base    [core infrastructure, no external deps]
│   ├── application.cpp/h
│   ├── config_manager.cpp/h
│   ├── log_manager.cpp/h
│   └── event_bus.cpp/h
│
├── disco_core_dcs     [DCS integration → depends on base + ws2_32]
│   ├── dcs_connection.cpp/h
│   ├── dcs_state.cpp/h
│   └── DiscoExportInterface.cpp/h
│
├── disco_core_voice   [Audio/Voice → depends on base + voice_engine]
│   ├── audio_device_manager.cpp/h
│   ├── audio_manager.cpp/h
│   └── voice_manager.cpp/h
│
└── disco_core_ui      [UI layer → depends on base + wxWidgets]
    ├── ui_event_queue.cpp/h
    └── DiscoApp/MainFrame/panels...
```

#### Library Definitions ([`cmake/feature_libraries.cmake`](cmake/feature_libraries.cmake))

| Library | Type | Dependencies | Compile Defs |
|---------|------|--------------|---------------|
| `disco_core_base` | STATIC | nlohmann_json::nlohmann_json | - |
| `disco_core_dcs` | STATIC | disco_core_base, ws2_32 | DISCO_HAS_DCS=1 |
| `disco_core_voice` | STATIC (or INTERFACE) | disco_core_base, disco_voice_engine | DISCO_HAS_AUDIO=1 |
| `disco_core_ui` | STATIC | disco_core_base, wxWidgets | DISCO_NO_WX=1 (if disabled) |

### Build Option Controls

These options are defined in [`CMakeLists.txt`](CMakeLists.txt:165-170):

```cmake
option(DISCO_BUILD_TESTS "Build test executables" OFF)
option(DISCO_RUN_TESTS_ON_BUILD "Run all CTest tests as part of full build" OFF)
option(DISCO_BUILD_AUDIO "Build audio subsystem (miniaudio)" ON)
option(DISCO_BUILD_UI    "Build wxWidgets UI" ON)
option(DISCO_DOWNLOAD_MODELS "Automatically download AI models" ON)
option(DISCO_USE_GPU "Enable GPU acceleration" OFF)
```

---

## 5. Voice Engine Integration

### Disco Voice Engine ([`voice_engine/CMakeLists.txt`](voice_engine/CMakeLists.txt))

The voice engine is a **static library** that provides both TTS (Text-to-Speech) and ASR (Automatic Speech Recognition):

#### Components
- **Sherpa-ONNX**: Primary voice engine with Piper models for TTS, Zipformer for ASR
- **espeak-ng**: Fallback speech synthesis
- **miniaudio**: Audio device abstraction layer
- **ONNX Runtime**: ONNX model inference backend

#### Build Output
- Static library: `lib/libdisco_voice_engine.a` (Linux) or `.lib` (Windows)
- Runtime DLLs copied to build output:
  - Sherpa-ONNX DLLs
  - libespeak-ng.dll

---

## 6. Testing Framework Integration

### Google Test Integration ([`CMakeLists.txt`](CMakeLists.txt:195-219))

When `DISCO_BUILD_TESTS=ON`, the build system:

1. **Fetches Google Test** via FetchContent (v1.14.0)
2. **Configures CTest** for test discovery and execution
3. **Creates two test executables**:
   - `disco_tests` - Unit tests
   - `disco_integration_tests` - Integration tests

### Test Targets

| Target | Description |
|--------|-------------|
| `disco_tests` | Unit tests (pattern matcher, aircraft modules, checklists, etc.) |
| `disco_integration_tests` | Integration tests for modes 1, 2, 7 and information mode |
| `disco_run_all_tests` | Custom target that runs CTest as part of full build |

### Running Tests

```bash
# Configure with tests enabled
cmake --preset x64-release -DDISCO_BUILD_TESTS=ON

# Build all targets including tests
cmake --build out/build/x64-release

# Run tests via CTest
cd out/build/x64-release && ctest --output-on-failure

# Or run specific test executable directly
out/build/x64-release/bin/Release/disco_tests.exe
```

---

## 7. Build Output Structure

### Default Output Layout

```
out/
├── build/
│   └── x64-release/           # Binary directory (preset-specific)
│       ├── bin/
│       │   └── DiscoFlightAssistant.exe    # Main executable
│       ├── lib/
│       │   ├── disco_voice_engine.lib      # Voice engine static lib
│       │   ├── disco_core_base.lib         # Core library
│       │   ├── disco_core_dcs.lib          # DCS integration
│       │   └── ...
│       └── data/                # Synced from source (POST_BUILD)
└── install/
    └── x64-release/             # Install destination
        ├── bin/
        ├── share/disco/
        │   ├── config/
        │   ├── patterns/
        │   └── aircraft/
```

### POST-BUILD Actions ([`CMakeLists.txt`](CMakeLists.txt:309-338))
The build system automatically:
1. **Syncs `data/` directory** next to the executable for runtime access
2. **Creates `logs/` directory** in build output
3. **Copies Sherpa-ONNX DLLs** from voice_engine external folder
4. **Copies libespeak-ng.dll** if present

---

## 8. Installation and Packaging

### CPack Configuration ([`cmake/install_config.cmake`](cmake/install_config.cmake))

The build system uses **CPack** for creating installation packages:

#### Package Components
| Component | Contents |
|-----------|----------|
| `Runtime` | Main executable, DLLs |
| `Data` | Config files, patterns, aircraft definitions |
| `Documentation` | README.md, LICENSE |

#### Platform-Specific Generators
| Platform | Package Formats |
|----------|----------------|
| Windows | ZIP, NSIS installer |
| Linux (Debian-based) | TGZ, DEB package |
| macOS | TGZ, DragNDrop disk image |

### Installation Prefix
- **Default**: `C:/Program Files/DiscoFlightAssistant` (Windows)
- **Override**: `-DCMAKE_INSTALL_PREFIX=<path>`

---

## 9. Build Commands Reference

### Standard Build Workflow

```bash
# Step 1: Configure with preset
cmake --preset x64-release

# Step 2: Build the main application
cmake --build out/build/x64-release --config Release

# Step 3: Run tests (if enabled)
cd out/build/x64-release && ctest --output-on-failure -C Release

# Step 4: Install to prefix
cmake --install out/build/x64-release --config Release
```

### Alternative Build Commands

```bash
# Using Visual Studio IDE
- Open CMakePresets.json in VS Code
- Select preset from status bar
- Press Ctrl+Shift+B (or use Build menu)

# Manual cmake invocation
cmake -B build -G "Visual Studio 18 2025" -A x64
cmake --build build --config Release
```

### Common CMake Options

```bash
# Disable UI build (console-only mode)
cmake --preset x64-release -DDISCO_BUILD_UI=OFF

# Enable tests
cmake --preset x64-release -DDISCO_BUILD_TESTS=ON

# Skip model downloads
cmake --preset x64-release -DDISCO_DOWNLOAD_MODELS=OFF

# Disable GPU acceleration (default)
cmake --preset x64-release -DDISCO_USE_GPU=OFF
```

---

## 10. Platform-Specific Considerations

### Windows-x64 Requirement

The build system enforces **x64 architecture** because DCS World 2.9.2+ only runs on 64-bit Windows:

```cmake
# Architecture verification (CMakeLists.txt:77-117)
if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "Build halted: x86 architecture not supported")
endif()
```

### MSVC Runtime Configuration ([`CMakeLists.txt`](CMakeLists.txt:66-71))

```cmake
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /MD")
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} /MDd")
```

This ensures **dynamic CRT linking** (`/MD` for Release, `/MDd` for Debug).

---

## 11. Build System Diagram

```
┌─────────────────────────────────────────────────────────────┐
│                    CMakePresets.json                         │
│  ┌──────────────┐         ┌──────────────┐                  │
│  │ x64-debug    │         │x64-release   │                  │
│  └──────────────┘         └──────────────┘                  │
└─────────────────┬──────────────────┬────────────────────────┘
                  │                  │
                  ▼                  ▼
┌─────────────────────────────────────────────────────────────┐
│                    CMakeLists.txt                            │
│  ┌──────────────────────────────────────────────────────┐   │
│  │ Configuration & Platform Checks                       │   │
│  │ - C++20 standard                                      │   │
│  │ - x64 architecture verification                        │   │
│  │ - MSVC runtime configuration                           │   │
│  └──────────────────────────────────────────────────────┘   │
│                            │                                  │
│                            ▼                                  │
│  ┌──────────────────────────────────────────────────────┐   │
│  │ include(cmake/dependencies.cmake)                      │   │
│  │ - FetchContent: nlohmann/json                          │   │
│  │ - Auto-download: miniaudio, wxWidgets                  │   │
│  └──────────────────────────────────────────────────────┘   │
│                            │                                  │
│                            ▼                                  │
│  ┌──────────────────────────────────────────────────────┐   │
│  │ include(cmake/feature_libraries.cmake)                 │   │
│  │ - disco_core_base                                      │   │
│  │ - disco_core_dcs                                       │   │
│  │ - disco_core_voice                                     │   │
│  │ - disco_core_ui                                        │   │
│  └──────────────────────────────────────────────────────┘   │
│                            │                                  │
│                            ▼                                  │
│  ┌──────────────────────────────────────────────────────┐   │
│  │ add_subdirectory(voice_engine)                         │   │
│  │ - disco_voice_engine (static lib)                      │   │
│  └──────────────────────────────────────────────────────┘   │
│                            │                                  │
│                            ▼                                  │
│  ┌──────────────────────────────────────────────────────┐   │
│  │ add_executable(DiscoFlightAssistant)                   │   │
│  │ target_link_libraries(..., disco_core)                 │   │
│  └──────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
```

---

## 12. Summary

The Disco build system is a **modern CMake-based** solution that emphasizes:

1. **Automation**: Automatic dependency downloading and configuration
2. **Modularity**: Feature library split allows flexible linking
3. **Standardization**: Presets ensure consistent builds across environments
4. **Testing Integration**: Google Test integrated via CTest
5. **Distribution Ready**: CPack generates installers for all platforms
6. **Platform Safety**: Enforces x64 requirement and handles MSVC runtime correctly

The system is designed to work seamlessly with both the **Visual Studio IDE** (via presets) and **command-line workflows** (Ninja generator), making it suitable for both development and CI/CD pipelines.
