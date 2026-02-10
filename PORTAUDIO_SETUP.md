# PortAudio Installation Guide

## Overview

PortAudio is a cross-platform audio I/O library required by the Jester Audio Subsystem.

## Windows

### Method 1: vcpkg (Recommended)

```powershell
# Install vcpkg if not already installed
git clone https://github.com/Microsoft/vcpkg.git
cd vcpkg
.\bootstrap-vcpkg.bat

# Install PortAudio
.\vcpkg install portaudio:x64-windows

# Integrate with Visual Studio (optional)
.\vcpkg integrate install

# When running CMake, specify the toolchain:
cmake -DCMAKE_TOOLCHAIN_FILE=[vcpkg root]/scripts/buildsystems/vcpkg.cmake ..
```

### Method 2: Manual Installation

1. Download pre-built binaries from: http://www.portaudio.com/download.html
2. Extract to a folder (e.g., `C:\PortAudio`)
3. When running CMake, set:
```powershell
cmake -DPORTAUDIO_INCLUDE_DIR="C:\PortAudio\include" `
      -DPORTAUDIO_LIBRARY="C:\PortAudio\lib\portaudio_x64.lib" ..
```

### Method 3: Build from Source

```powershell
# Download source
git clone https://github.com/PortAudio/portaudio.git
cd portaudio

# Build
mkdir build
cd build
cmake ..
cmake --build . --config Release

# Install
cmake --install .
```

## Linux

### Ubuntu/Debian

```bash
sudo apt-get update
sudo apt-get install portaudio19-dev
```

### Fedora/RHEL

```bash
sudo dnf install portaudio-devel
```

### Arch Linux

```bash
sudo pacman -S portaudio
```

### Build from Source

```bash
# Install dependencies
sudo apt-get install libasound2-dev libjack-dev

# Download and build
git clone https://github.com/PortAudio/portaudio.git
cd portaudio
./configure
make
sudo make install
sudo ldconfig
```

## macOS

### Homebrew (Recommended)

```bash
brew install portaudio
```

### MacPorts

```bash
sudo port install portaudio
```

### Build from Source

```bash
# Install Xcode command line tools
xcode-select --install

# Download and build
git clone https://github.com/PortAudio/portaudio.git
cd portaudio
./configure
make
sudo make install
```

## Verifying Installation

### Check if PortAudio is found by CMake

```bash
cd JesterVoiceControlSystem
cmake -S . -B build
```

Look for output:
```
-- Found PortAudio: /path/to/libportaudio.so
PortAudio found: /path/to/libportaudio.so
```

If **not found**:
```
PortAudio not found - audio subsystem will not be available
```

### Test with Audio Demo

```bash
# Build
cmake --build build

# Run audio demo (only built if PortAudio found)
./build/bin/audio_demo
```

You should see:
```
==============================================
Jester Audio Subsystem Demo
==============================================

[AudioDeviceManager] Initializing PortAudio...
[AudioDeviceManager] Found 4 audio devices
  [IN]  0: Microphone (USB Audio) [DEFAULT]
  [OUT] 2: Speakers (USB Audio) [DEFAULT]
```

## Troubleshooting

### Windows: "Cannot find portaudio.lib"

**Solution**: Use vcpkg method or set paths manually:
```powershell
cmake -DPORTAUDIO_INCLUDE_DIR="path/to/include" `
      -DPORTAUDIO_LIBRARY="path/to/portaudio.lib" ..
```

### Linux: "Package 'portaudio-2.0' not found"

**Solution**: Install dev package:
```bash
sudo apt-get install portaudio19-dev pkg-config
```

### macOS: "library not found for -lportaudio"

**Solution**: Ensure Homebrew is in PATH:
```bash
export PATH="/usr/local/bin:$PATH"
cmake ..
```

### CMake doesn't find PortAudio

**Manual hints**:
```bash
cmake -DPORTAUDIO_INCLUDE_DIR="/usr/local/include" \
      -DPORTAUDIO_LIBRARY="/usr/local/lib/libportaudio.so" ..
```

### "undefined symbol: Pa_Initialize"

**Solution**: PortAudio library not linked. Check CMakeLists.txt has:
```cmake
target_link_libraries(your_target PRIVATE ${PORTAUDIO_LIBRARIES})
```

## Version Requirements

- **Minimum**: PortAudio v19 (v19.6.0+)
- **Recommended**: Latest stable (v19.7.0)

Check version:
```bash
# Linux/macOS
pkg-config --modversion portaudio-2.0

# Windows (if installed via vcpkg)
vcpkg list | findstr portaudio
```

## Platform-Specific Notes

### Windows

- Uses WASAPI backend (Windows Audio Session API)
- Supports ASIO for low-latency (requires ASIO drivers)
- MME backend available as fallback

### Linux

- Uses ALSA backend by default
- JACK support available (install libjack-dev)
- PulseAudio support included

### macOS

- Uses CoreAudio backend
- Low latency out of the box
- Automatic device detection

## Audio Backend Selection

PortAudio auto-selects the best backend, but you can override:

### Windows

```cpp
// Force WASAPI (modern, low-latency)
PaWasapiStreamInfo wasapi_info;
// ... configure and use

// Or use DirectSound (older, higher latency)
// ... select DS backend
```

### Linux

```cpp
// Prefer ALSA
export PA_ALSA_PLUGHW=1

// Or use JACK for pro audio
// Connect via qjackctl
```

## Next Steps

After installing PortAudio:

1. ✅ Verify installation with CMake
2. ✅ Build audio_demo
3. ✅ Run demo to test devices
4. ⏳ Integrate with ASR/TTS
5. ⏳ Add PTT controller
6. ⏳ Implement VAD

## Resources

- **PortAudio Homepage**: http://www.portaudio.com/
- **Documentation**: http://www.portaudio.com/docs/
- **GitHub**: https://github.com/PortAudio/portaudio
- **Tutorial**: http://www.portaudio.com/docs/v19-doxydocs/tutorial_start.html

---

**Last Updated**: 2024  
**For**: Jester Voice Control System v0.5.0
