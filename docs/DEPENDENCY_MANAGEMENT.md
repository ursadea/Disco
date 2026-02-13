# Dependency Management Strategy - Implementation Guide

## Overview

The Jester Voice Control System uses a modern, automatic dependency management approach that requires **zero manual setup**. All dependencies are automatically downloaded and built by CMake.

## Quick Start

### First-Time Build

```bash
# Clone repository
git clone --recursive https://github.com/yourorg/jester.git
cd jester

# Configure and build (everything downloads automatically)
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release

# Run
./build/bin/JesterVoiceControlSystem
```

**That's it!** No need to manually install anything.

## Build Options

Control which features to build:

```bash
cmake -B build \
    -DJESTER_BUILD_AUDIO=ON \      # Audio subsystem (PortAudio)
    -DJESTER_BUILD_ASR=OFF \        # ASR subsystem (not yet implemented)
    -DJESTER_BUILD_TTS=OFF \        # TTS subsystem (not yet implemented)
    -DJESTER_BUILD_TESTS=ON \       # Test executables
    -DJESTER_DOWNLOAD_MODELS=ON \   # Auto-download AI models
    -DJESTER_USE_GPU=OFF            # GPU acceleration (future)
```

## Dependency Categories

### 1. Header-Only Libraries (Vendored)

**Already included in repository - no download needed.**

| Library | Purpose | Size |
|---------|---------|------|
| nlohmann/json | JSON parsing | ~1 MB |
| Nuklear | UI rendering | ~300 KB |

**Implementation**: FetchContent (nlohmann/json) or direct include (Nuklear)

### 2. Binary Libraries (Built from Source)

**Automatically downloaded and built by CMake.**

| Library | Purpose | Build Time | Size |
|---------|---------|------------|------|
| PortAudio | Audio I/O | ~2 min | ~5 MB |

**Implementation**: FetchContent with GIT_REPOSITORY

**Status**: ✅ Currently implemented

### 3. Future Dependencies (Not Yet Implemented)

| Library | Purpose | Status |
|---------|---------|--------|
| Whisper.cpp | Speech recognition | ⏳ Planned Phase 1 |
| ONNX Runtime | TTS engine | ⏳ Planned Phase 1 |
| Piper | TTS voices | ⏳ Planned Phase 1 |

## Current Implementation

### Dependency Tree

```
JesterVoiceControlSystem
├── nlohmann_json (FetchContent)
│   └── Header-only, auto-downloaded
├── PortAudio (FetchContent) [if JESTER_BUILD_AUDIO=ON]
│   └── Built from source, ~2 min compile
├── Nuklear (Direct include)
│   └── src/ui/nuklear.h (vendored)
└── Windows APIs (System)
    ├── ws2_32.lib (sockets)
    ├── gdi32.lib (UI rendering)
    ├── user32.lib (window management)
    └── msimg32.lib (alpha blending)
```

### CMake Structure

```
jester/
├── CMakeLists.txt                    # Main configuration
├── cmake/
│   ├── dependencies.cmake            # Dependency management
│   ├── download_models.cmake         # AI model downloads
│   └── install_config.cmake          # Installation rules
├── data/
│   ├── models/                       # AI models (auto-downloaded)
│   │   └── .gitignore               # Don't commit large files
│   ├── voices/                       # TTS voices (auto-downloaded)
│   │   └── .gitignore
│   ├── config/                       # Configuration files
│   │   └── config.json
│   ├── patterns/                     # Conversation patterns
│   │   ├── common_patterns.json
│   │   └── f4e_patterns.json
│   └── aircraft/                     # Aircraft definitions
│       └── f4e_controls.json
├── src/                              # Source code
└── build/                            # Build directory (gitignored)
```

## Detailed Dependency Information

### nlohmann/json

**Version**: 3.11.2  
**Method**: FetchContent from GitHub releases  
**Purpose**: JSON parsing for configuration and data files  
**Size**: ~1 MB (header-only)  
**Build Time**: 0s (header-only)  
**License**: MIT  

**Implementation**:
```cmake
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.2
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(nlohmann_json)
```

### PortAudio

**Version**: v19.7.0  
**Method**: FetchContent from GitHub  
**Purpose**: Cross-platform audio input/output  
**Size**: ~5 MB compiled  
**Build Time**: ~2 minutes  
**License**: MIT-like  
**Optional**: Can be disabled with `-DJESTER_BUILD_AUDIO=OFF`

**Implementation**:
```cmake
FetchContent_Declare(
    portaudio
    GIT_REPOSITORY https://github.com/PortAudio/portaudio.git
    GIT_TAG v19.7.0
    GIT_SHALLOW TRUE
)

# Build as static library
set(PA_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(PA_BUILD_STATIC ON CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(portaudio)
```

**Backends**:
- Windows: WASAPI (modern), DirectSound (fallback)
- Linux: ALSA, JACK (if available)
- macOS: CoreAudio

### Nuklear

**Version**: Latest (vendored in repository)  
**Method**: Direct include from src/ui/nuklear.h  
**Purpose**: Immediate-mode GUI library  
**Size**: ~300 KB (single header)  
**Build Time**: 0s (header-only, compiled with project)  
**License**: Public Domain / MIT  

**Files**:
- `src/ui/nuklear.h` - Main library
- `src/ui/nuklear_gdi.h` - GDI backend for Windows

## Build Process

### First Build

```
1. CMake Configure Phase
   ├── Parse CMakeLists.txt
   ├── Include cmake/dependencies.cmake
   │   ├── Download nlohmann_json (~5s)
   │   └── Download PortAudio source (~10s)
   ├── Include cmake/download_models.cmake
   │   └── Check for AI models (none yet)
   └── Generate build files (~5s)
   
2. CMake Build Phase
   ├── Build PortAudio (~2 min)
   ├── Compile Jester source (~1 min)
   └── Link executable (~10s)

Total: ~3-4 minutes
```

### Subsequent Builds

```
1. CMake Configure Phase
   ├── Dependencies already downloaded
   └── Quick configure (~2s)
   
2. CMake Build Phase
   ├── PortAudio already built (cached)
   ├── Only recompile changed Jester files (~10s)
   └── Link executable (~5s)

Total: ~20 seconds (incremental)
```

## Build Configurations

### Debug Build (Default)

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

**Features**:
- Debugging symbols included
- Optimizations disabled
- Assertions enabled
- Larger binaries (~5 MB)
- Slower runtime

### Release Build

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

**Features**:
- Optimizations enabled (O3/Ox)
- Debugging symbols stripped
- Assertions disabled
- Smaller binaries (~2 MB)
- Faster runtime

### MinSizeRel Build

```bash
cmake -B build -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build --config MinSizeRel
```

**Features**:
- Size optimizations (Os)
- Smallest binaries (~1.5 MB)
- Still fast

## Platform-Specific Notes

### Windows

**Build Tools**: Visual Studio 2019+ or Ninja with MSVC
**CMake**: 3.20+  
**Generator**: Ninja (faster) or Visual Studio

```powershell
# Using Visual Studio
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release

# Using Ninja (faster)
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

**Dependencies Built**:
- PortAudio with WASAPI backend
- Nuklear with GDI backend

### Linux

**Build Tools**: GCC 11+ or Clang 12+
**CMake**: 3.20+  
**System Packages**: None required (all built from source)

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

**Dependencies Built**:
- PortAudio with ALSA backend

### macOS

**Build Tools**: Xcode Command Line Tools
**CMake**: 3.20+  
**Homebrew**: Not required

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(sysctl -n hw.ncpu)
```

**Dependencies Built**:
- PortAudio with CoreAudio backend

## Offline Builds

After the first successful build, all dependencies are cached:

```
~/.cmake/                           # CMake cache
build/_deps/                        # Dependency sources
    ├── nlohmann_json-src/
    ├── nlohmann_json-build/
    ├── portaudio-src/
    └── portaudio-build/
```

**Subsequent builds work offline:**
```bash
# No internet required
cmake --build build --config Release
```

## Troubleshooting

### "Could not resolve host" during FetchContent

**Cause**: No internet connection  
**Solution**: Use existing build directory or check network

### PortAudio build fails on Linux

**Cause**: Missing ALSA development files  
**Solution**: Install alsa-lib-devel (should not be needed with our setup)

If you still get errors:
```bash
# Fedora/RHEL
sudo dnf install alsa-lib-devel

# Ubuntu/Debian
sudo apt-get install libasound2-dev
```

### Slow first build

**Cause**: Downloading and building dependencies  
**Solution**: Normal - only happens once. Subsequent builds are fast.

### Out of disk space

**Cause**: Build artifacts take ~500 MB  
**Solution**: 
```bash
# Clean build directory
rm -rf build/
```

## Advanced Usage

### Specify Dependency Versions

Edit `cmake/dependencies.cmake`:
```cmake
FetchContent_Declare(
    portaudio
    GIT_TAG v19.7.0  # Change version here
)
```

### Use System-Installed Dependencies

```bash
# Use system PortAudio instead of building
cmake -B build -DJESTER_BUILD_AUDIO=OFF
# Then manually link if needed
```

### Force Rebuild of Dependencies

```bash
# Delete dependency cache
rm -rf build/_deps/

# Reconfigure
cmake -B build
```

## CI/CD Integration

### GitHub Actions Example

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
    
    - name: Configure
      run: cmake -B build -DCMAKE_BUILD_TYPE=Release
    
    - name: Build
      run: cmake --build build --config Release
    
    - name: Test
      run: ctest --test-dir build -C Release
```

Dependencies are automatically downloaded and cached by GitHub Actions.

## Future Enhancements

### Phase 1: ASR Integration

Will add:
- Whisper.cpp (built from source)
- Whisper models (auto-downloaded, ~74 MB)

```bash
cmake -B build -DJESTER_BUILD_ASR=ON
```

### Phase 2: TTS Integration

Will add:
- ONNX Runtime (pre-built binaries, ~50 MB)
- Piper voices (auto-downloaded, ~18 MB)

```bash
cmake -B build -DJESTER_BUILD_TTS=ON
```

### Phase 3: GPU Acceleration

Will add:
- CUDA Toolkit (system-installed or bundled)
- DirectML support (Windows)

```bash
cmake -B build -DJESTER_USE_GPU=ON
```

## Summary

| Aspect | Status |
|--------|--------|
| Zero manual setup | ✅ Yes |
| Cross-platform | ✅ Windows/Linux/macOS |
| Offline builds | ✅ After first build |
| CI/CD friendly | ✅ Works in automated builds |
| Version locked | ✅ Specific versions |
| Incremental builds | ✅ < 30 seconds |

**Total build time (first)**: 3-4 minutes  
**Total build time (incremental)**: < 30 seconds  
**Disk space required**: ~500 MB  

---

**Last Updated**: 2024  
**For**: Jester Voice Control System v1.0.0
