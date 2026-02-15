# Dependency Management Strategy

## Overview

All external dependencies should be automatically handled by the build system with **zero user intervention**. Users should be able to clone the repository and build immediately without installing anything manually.

## Core Principles

1. **Zero Manual Setup** - No "install this first" steps
2. **Reproducible Builds** - Same source = same binary, every time
3. **Offline-Capable** - Can build without internet (after first clone)
4. **Version Locked** - Specific versions of dependencies, no surprises
5. **Cross-Platform** - Same approach works on Windows, Linux, macOS

## Dependency Categories

### Category 1: Header-Only Libraries (Easiest)

**Method:** Vendor directly into repository

**Libraries:**
- Nuklear (UI)
- nlohmann/json (JSON parsing)
- moodycamel::ReaderWriterQueue (lock-free queues)

**Implementation:**
```
jester/
├── external/
│   ├── nuklear/
│   │   ├── nuklear.h
│   │   └── nuklear_gdi.h
│   ├── json/
│   │   └── json.hpp
│   └── readerwriterqueue/
│       └── readerwriterqueue.h
```

**CMakeLists.txt:**
```cmake
# Header-only libraries - just add include directory
target_include_directories(jester PRIVATE 
    ${CMAKE_SOURCE_DIR}/external/nuklear
    ${CMAKE_SOURCE_DIR}/external/json
    ${CMAKE_SOURCE_DIR}/external/readerwriterqueue
)
```

### Category 2: Binary Libraries (Build from Source)

**Method:** Git submodules + CMake ExternalProject or FetchContent

**Libraries:**
- PortAudio (audio I/O)
- ONNX Runtime (ASR/TTS inference)
- Whisper.cpp (ASR engine)
- Piper (TTS engine)

**Implementation Using FetchContent (Preferred):**

```cmake
include(FetchContent)

# PortAudio
FetchContent_Declare(
    portaudio
    GIT_REPOSITORY https://github.com/PortAudio/portaudio.git
    GIT_TAG v19.7.0
    GIT_SHALLOW TRUE
)

set(PA_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(PA_BUILD_STATIC ON CACHE BOOL "" FORCE)
set(PA_DLL_LINK_WITH_STATIC_RUNTIME OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(portaudio)

target_link_libraries(jester PRIVATE portaudio_static)
```

**Alternative: Git Submodules (More Control):**

```bash
# Setup once (developer does this, committed to repo)
git submodule add https://github.com/PortAudio/portaudio.git external/portaudio
git submodule add https://github.com/ggerganov/whisper.cpp.git external/whisper.cpp
git submodule update --init --recursive
```

**CMakeLists.txt:**
```cmake
# Build PortAudio as part of our build
add_subdirectory(external/portaudio)
target_link_libraries(jester PRIVATE portaudio_static)

# Build Whisper.cpp
add_subdirectory(external/whisper.cpp)
target_link_libraries(jester PRIVATE whisper)
```

**User Clone:**
```bash
# Single command gets everything
git clone --recursive https://github.com/yourorg/jester.git
cd jester
cmake -B build
cmake --build build
```

### Category 3: Precompiled Binaries (Complex Libraries)

**Method:** Download and cache during CMake configure

**Libraries:**
- ONNX Runtime (large, complex build)
- Piper TTS models (pre-trained, large files)
- Whisper ONNX models

**Implementation:**

```cmake
# Download ONNX Runtime binaries
include(FetchContent)

if(WIN32)
    set(ONNX_URL "https://github.com/microsoft/onnxruntime/releases/download/v1.16.0/onnxruntime-win-x64-1.16.0.zip")
    set(ONNX_HASH "SHA256=...")
elseif(UNIX AND NOT APPLE)
    set(ONNX_URL "https://github.com/microsoft/onnxruntime/releases/download/v1.16.0/onnxruntime-linux-x64-1.16.0.tgz")
    set(ONNX_HASH "SHA256=...")
elseif(APPLE)
    set(ONNX_URL "https://github.com/microsoft/onnxruntime/releases/download/v1.16.0/onnxruntime-osx-arm64-1.16.0.tgz")
    set(ONNX_HASH "SHA256=...")
endif()

FetchContent_Declare(
    onnxruntime
    URL ${ONNX_URL}
    URL_HASH ${ONNX_HASH}
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_MakeAvailable(onnxruntime)

# Link against downloaded binaries
target_include_directories(jester PRIVATE ${onnxruntime_SOURCE_DIR}/include)
target_link_libraries(jester PRIVATE ${onnxruntime_SOURCE_DIR}/lib/onnxruntime.lib)
```

### Category 4: Large Data Files (Models, Voices)

**Method:** Separate download script + CDN hosting

**Files:**
- Whisper models (39MB - 1.5GB depending on size)
- Piper TTS voices (10-50MB each)

**Implementation:**

**download_models.cmake:**
```cmake
# Download Whisper base model if not present
set(MODEL_DIR "${CMAKE_SOURCE_DIR}/data/models")
set(WHISPER_BASE_URL "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base.bin")
set(WHISPER_BASE_FILE "${MODEL_DIR}/whisper-base.bin")

if(NOT EXISTS ${WHISPER_BASE_FILE})
    message(STATUS "Downloading Whisper base model...")
    file(DOWNLOAD 
        ${WHISPER_BASE_URL}
        ${WHISPER_BASE_FILE}
        SHOW_PROGRESS
        TIMEOUT 300
        TLS_VERIFY ON
    )
    message(STATUS "Whisper base model downloaded")
else()
    message(STATUS "Whisper base model already exists")
endif()

# Download Piper voice
set(VOICE_DIR "${CMAKE_SOURCE_DIR}/data/voices")
set(PIPER_VOICE_URL "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium/en_US-lessac-medium.onnx")
set(PIPER_VOICE_FILE "${VOICE_DIR}/en_US-lessac-medium.onnx")

if(NOT EXISTS ${PIPER_VOICE_FILE})
    message(STATUS "Downloading Piper voice...")
    file(DOWNLOAD 
        ${PIPER_VOICE_URL}
        ${PIPER_VOICE_FILE}
        SHOW_PROGRESS
        TIMEOUT 300
        TLS_VERIFY ON
    )
endif()
```

**Include in main CMakeLists.txt:**
```cmake
# Download models during configure
include(cmake/download_models.cmake)
```

**Alternative: Post-build download:**
```cmake
add_custom_command(TARGET jester POST_BUILD
    COMMAND ${CMAKE_COMMAND} -P ${CMAKE_SOURCE_DIR}/cmake/download_models.cmake
    COMMENT "Downloading AI models..."
)
```

## Complete Project Structure

```
jester/
├── CMakeLists.txt                    # Main build file
├── cmake/
│   ├── dependencies.cmake            # Dependency management
│   ├── download_models.cmake         # Model downloads
│   └── install_config.cmake          # Installation rules
├── external/                         # Vendored dependencies
│   ├── nuklear/                      # Header-only (committed)
│   │   ├── nuklear.h
│   │   └── nuklear_gdi.h
│   ├── json/                         # Header-only (committed)
│   │   └── json.hpp
│   ├── readerwriterqueue/            # Header-only (committed)
│   │   └── readerwriterqueue.h
│   ├── portaudio/                    # Git submodule (built from source)
│   │   └── [portaudio source]
│   ├── whisper.cpp/                  # Git submodule (built from source)
│   │   └── [whisper.cpp source]
│   └── .gitignore                    # Ignore build artifacts
├── src/                              # Application source
├── data/                             # Runtime data (downloaded by CMake)
│   ├── models/                       # ASR models (auto-downloaded)
│   │   ├── whisper-base.bin
│   │   └── .gitignore                # Don't commit large files
│   ├── voices/                       # TTS voices (auto-downloaded)
│   │   ├── en_US-lessac-medium.onnx
│   │   └── .gitignore
│   └── config/
│       └── config.json               # User config (committed)
└── build/                            # Build directory (gitignored)
```

## Root CMakeLists.txt (Complete)

```cmake
cmake_minimum_required(VERSION 3.20)
project(Jester VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Options
option(JESTER_BUILD_TESTS "Build tests" ON)
option(JESTER_DOWNLOAD_MODELS "Download AI models during build" ON)
option(JESTER_USE_GPU "Enable GPU acceleration" OFF)

# Include dependency management
include(cmake/dependencies.cmake)

# Source files
file(GLOB_RECURSE JESTER_SOURCES
    "src/core/*.cpp"
    "src/ui/*.cpp"
    "src/audio/*.cpp"
    "src/asr/*.cpp"
    "src/tts/*.cpp"
    "src/conversation/*.cpp"
    "src/modes/*.cpp"
    "src/aircraft/*.cpp"
    "src/sequencing/*.cpp"
    "src/dcs/*.cpp"
)

# Main executable
add_executable(jester src/main.cpp ${JESTER_SOURCES})

# Include directories
target_include_directories(jester PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/external/nuklear
    ${CMAKE_SOURCE_DIR}/external/json
    ${CMAKE_SOURCE_DIR}/external/readerwriterqueue
)

# Link libraries (from dependencies.cmake)
target_link_libraries(jester PRIVATE
    portaudio_static
    whisper
    ${ONNXRUNTIME_LIBRARIES}
)

# Windows-specific
if(WIN32)
    target_link_libraries(jester PRIVATE gdi32 winmm ws2_32)
endif()

# Download models if enabled
if(JESTER_DOWNLOAD_MODELS)
    include(cmake/download_models.cmake)
endif()

# Installation
include(cmake/install_config.cmake)

# Tests
if(JESTER_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
```

## cmake/dependencies.cmake

```cmake
include(FetchContent)

# ========================================
# Header-Only Libraries (Vendored)
# ========================================
# These are already in external/ directory
# Just need to add include paths (done in main CMakeLists.txt)

# ========================================
# PortAudio (Build from Source)
# ========================================
message(STATUS "Configuring PortAudio...")

FetchContent_Declare(
    portaudio
    GIT_REPOSITORY https://github.com/PortAudio/portaudio.git
    GIT_TAG v19.7.0
    GIT_SHALLOW TRUE
)

# PortAudio options
set(PA_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(PA_BUILD_STATIC ON CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(portaudio)

# ========================================
# Whisper.cpp (Build from Source)
# ========================================
message(STATUS "Configuring Whisper.cpp...")

FetchContent_Declare(
    whisper
    GIT_REPOSITORY https://github.com/ggerganov/whisper.cpp.git
    GIT_TAG v1.5.4
    GIT_SHALLOW TRUE
)

# Whisper options
set(WHISPER_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

if(JESTER_USE_GPU)
    set(WHISPER_CUBLAS ON CACHE BOOL "" FORCE)
endif()

FetchContent_MakeAvailable(whisper)

# ========================================
# ONNX Runtime (Download Prebuilt)
# ========================================
message(STATUS "Configuring ONNX Runtime...")

set(ONNX_VERSION "1.16.0")

if(WIN32)
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        set(ONNX_PLATFORM "win-x64")
        set(ONNX_LIB_NAME "onnxruntime.lib")
        set(ONNX_DLL_NAME "onnxruntime.dll")
    else()
        set(ONNX_PLATFORM "win-x86")
        set(ONNX_LIB_NAME "onnxruntime.lib")
        set(ONNX_DLL_NAME "onnxruntime.dll")
    endif()
elseif(UNIX AND NOT APPLE)
    set(ONNX_PLATFORM "linux-x64")
    set(ONNX_LIB_NAME "libonnxruntime.so")
elseif(APPLE)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "arm64")
        set(ONNX_PLATFORM "osx-arm64")
    else()
        set(ONNX_PLATFORM "osx-x64")
    endif()
    set(ONNX_LIB_NAME "libonnxruntime.dylib")
endif()

set(ONNX_URL "https://github.com/microsoft/onnxruntime/releases/download/v${ONNX_VERSION}/onnxruntime-${ONNX_PLATFORM}-${ONNX_VERSION}.tgz")

FetchContent_Declare(
    onnxruntime
    URL ${ONNX_URL}
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_MakeAvailable(onnxruntime)

# Set ONNX Runtime variables for linking
set(ONNXRUNTIME_INCLUDE_DIR "${onnxruntime_SOURCE_DIR}/include")
set(ONNXRUNTIME_LIB_DIR "${onnxruntime_SOURCE_DIR}/lib")

if(WIN32)
    set(ONNXRUNTIME_LIBRARIES "${ONNXRUNTIME_LIB_DIR}/${ONNX_LIB_NAME}")
    # Copy DLL to output directory
    add_custom_command(TARGET jester POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ONNXRUNTIME_LIB_DIR}/${ONNX_DLL_NAME}"
        $<TARGET_FILE_DIR:jester>
    )
else()
    set(ONNXRUNTIME_LIBRARIES "${ONNXRUNTIME_LIB_DIR}/${ONNX_LIB_NAME}")
endif()

target_include_directories(jester PRIVATE ${ONNXRUNTIME_INCLUDE_DIR})

message(STATUS "Dependencies configured successfully")
```

## cmake/download_models.cmake

```cmake
# Create directories
file(MAKE_DIRECTORY "${CMAKE_SOURCE_DIR}/data/models")
file(MAKE_DIRECTORY "${CMAKE_SOURCE_DIR}/data/voices")

# ========================================
# Whisper Model
# ========================================
set(WHISPER_MODEL_URL "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base.bin")
set(WHISPER_MODEL_FILE "${CMAKE_SOURCE_DIR}/data/models/whisper-base.bin")

if(NOT EXISTS ${WHISPER_MODEL_FILE})
    message(STATUS "Downloading Whisper base model (74 MB)...")
    file(DOWNLOAD 
        ${WHISPER_MODEL_URL}
        ${WHISPER_MODEL_FILE}
        SHOW_PROGRESS
        STATUS DOWNLOAD_STATUS
        TIMEOUT 600
    )
    
    list(GET DOWNLOAD_STATUS 0 STATUS_CODE)
    if(NOT STATUS_CODE EQUAL 0)
        message(WARNING "Failed to download Whisper model. You can download it manually from: ${WHISPER_MODEL_URL}")
    else()
        message(STATUS "Whisper model downloaded successfully")
    endif()
else()
    message(STATUS "Whisper model already exists")
endif()

# ========================================
# Piper TTS Voice
# ========================================
set(PIPER_VOICE_URL "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium/en_US-lessac-medium.onnx")
set(PIPER_CONFIG_URL "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium/en_US-lessac-medium.onnx.json")

set(PIPER_VOICE_FILE "${CMAKE_SOURCE_DIR}/data/voices/en_US-lessac-medium.onnx")
set(PIPER_CONFIG_FILE "${CMAKE_SOURCE_DIR}/data/voices/en_US-lessac-medium.onnx.json")

if(NOT EXISTS ${PIPER_VOICE_FILE})
    message(STATUS "Downloading Piper TTS voice (18 MB)...")
    file(DOWNLOAD 
        ${PIPER_VOICE_URL}
        ${PIPER_VOICE_FILE}
        SHOW_PROGRESS
        STATUS DOWNLOAD_STATUS
        TIMEOUT 300
    )
    
    list(GET DOWNLOAD_STATUS 0 STATUS_CODE)
    if(NOT STATUS_CODE EQUAL 0)
        message(WARNING "Failed to download Piper voice")
    else()
        message(STATUS "Piper voice downloaded successfully")
    endif()
else()
    message(STATUS "Piper voice already exists")
endif()

if(NOT EXISTS ${PIPER_CONFIG_FILE})
    message(STATUS "Downloading Piper voice config...")
    file(DOWNLOAD 
        ${PIPER_CONFIG_URL}
        ${PIPER_CONFIG_FILE}
        TIMEOUT 60
    )
endif()

message(STATUS "Model download complete")
```

## cmake/install_config.cmake

```cmake
# Installation configuration

# Install executable
install(TARGETS jester
    RUNTIME DESTINATION bin
)

# Install data files
install(DIRECTORY ${CMAKE_SOURCE_DIR}/data/
    DESTINATION share/jester/data
    PATTERN "*.gitignore" EXCLUDE
)

# Install runtime DLLs (Windows)
if(WIN32)
    install(FILES ${ONNXRUNTIME_LIB_DIR}/${ONNX_DLL_NAME}
        DESTINATION bin
    )
    
    # Install PortAudio if built as shared
    if(TARGET portaudio)
        install(TARGETS portaudio
            RUNTIME DESTINATION bin
        )
    endif()
endif()

# Create install package
set(CPACK_GENERATOR "ZIP")
set(CPACK_PACKAGE_NAME "Jester")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_VENDOR "Jester Development Team")
include(CPack)
```

## .gitignore

```gitignore
# Build directories
build/
cmake-build-*/
out/

# Downloaded models (large files)
data/models/*.bin
data/models/*.onnx
data/voices/*.onnx

# Build artifacts
*.o
*.obj
*.exe
*.dll
*.so
*.dylib

# IDE files
.vs/
.vscode/
.idea/
*.user
*.suo

# OS files
.DS_Store
Thumbs.db
```

## User Experience

### First-Time Build

```bash
# Clone repository (includes submodules)
git clone --recursive https://github.com/yourorg/jester.git
cd jester

# Build (this automatically downloads everything)
cmake -B build
cmake --build build --config Release

# Run
./build/bin/jester
```

**What happens automatically:**
1. ✅ PortAudio source downloaded and built
2. ✅ Whisper.cpp source downloaded and built
3. ✅ ONNX Runtime binaries downloaded
4. ✅ Whisper base model downloaded (74 MB)
5. ✅ Piper voice downloaded (18 MB)
6. ✅ Everything linked and ready to run

**Total time:** 5-10 minutes depending on internet speed and CPU

### Offline Build

After first successful build:

```bash
# All dependencies cached, no internet needed
cmake --build build --config Release
```

**Build time:** 2-5 minutes (just compiling your code)

## CI/CD Integration

**GitHub Actions:**

```yaml
name: Build

on: [push, pull_request]

jobs:
  build:
    runs-on: ${{ matrix.os }}
    strategy:
      matrix:
        os: [windows-latest, ubuntu-latest, macos-latest]
        
    steps:
    - uses: actions/checkout@v3
      with:
        submodules: recursive
        
    - name: Configure CMake
      run: cmake -B build -DCMAKE_BUILD_TYPE=Release
      
    - name: Build
      run: cmake --build build --config Release
      
    - name: Test
      run: ctest --test-dir build -C Release
      
    - name: Package
      run: cmake --build build --target package
      
    - name: Upload Artifact
      uses: actions/upload-artifact@v3
      with:
        name: jester-${{ matrix.os }}
        path: build/Jester-*.zip
```

## Advanced: Optional GPU Support

```cmake
# User can enable GPU at configure time
cmake -B build -DJESTER_USE_GPU=ON

# This enables:
# - CUDA support for Whisper.cpp
# - DirectML/CUDA for ONNX Runtime
```

## Distribution Package

**Create installer:**

```bash
# Build release package
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
cmake --build build --target package

# Output: Jester-1.0.0-win64.zip
```

**Contents of package:**
```
Jester-1.0.0/
├── bin/
│   ├── jester.exe
│   ├── onnxruntime.dll
│   └── portaudio_x64.dll
├── share/jester/data/
│   ├── models/
│   │   └── whisper-base.bin
│   ├── voices/
│   │   └── en_US-lessac-medium.onnx
│   └── config/
│       └── config.json
└── README.txt
```

**User just unzips and runs!**

## Benefits

1. ✅ **Zero setup** - git clone → cmake → done
2. ✅ **Reproducible** - exact versions locked
3. ✅ **Cross-platform** - same approach everywhere
4. ✅ **Offline-capable** - after first build
5. ✅ **CI-friendly** - works in automated builds
6. ✅ **Distributable** - single package with everything
7. ✅ **Version controlled** - dependencies tracked in Git

## Migration Plan

### Phase 1: Header-Only Libraries (Day 1)
- Copy Nuklear, nlohmann/json to `external/`
- Update CMakeLists.txt
- Test build

### Phase 2: Git Submodules (Day 2)
- Add PortAudio, Whisper.cpp as submodules
- Create `cmake/dependencies.cmake`
- Test build from clean clone

### Phase 3: ONNX Runtime (Day 3)
- Add FetchContent for ONNX Runtime
- Test on Windows, Linux, macOS
- Handle DLL copying

### Phase 4: Models (Day 4)
- Create `cmake/download_models.cmake`
- Add download logic
- Test with/without internet
- Add .gitignore for large files

### Phase 5: Installation (Day 5)
- Create `cmake/install_config.cmake`
- Test CPack generation
- Create end-user package

**Total migration time:** ~1 week

## Documentation for Users

**README.md:**

```markdown
# Jester Voice Control System

## Quick Start

### Requirements
- CMake 3.20+
- C++17 compiler (MSVC 2022, GCC 11+, Clang 12+)
- Internet connection (first build only)

### Build

```bash
git clone --recursive https://github.com/yourorg/jester.git
cd jester
cmake -B build
cmake --build build --config Release
```

That's it! All dependencies download automatically.

### Run

```bash
./build/bin/jester
```

## Advanced

### GPU Acceleration

```bash
cmake -B build -DJESTER_USE_GPU=ON
```

### Skip Model Download

```bash
cmake -B build -DJESTER_DOWNLOAD_MODELS=OFF
# Manually place models in data/models/
```
```

## Summary

This approach eliminates **all** manual dependency installation:

| Dependency | Old Way | New Way |
|------------|---------|---------|
| PortAudio | Manual install | Auto-built from source |
| Nuklear | Copy files | Vendored in repo |
| ONNX Runtime | Download manually | Auto-downloaded by CMake |
| Whisper | Build separately | Auto-built as submodule |
| Models | Download manually | Auto-downloaded by CMake |

**Result:** Professional, user-friendly build system that "just works" ✨

