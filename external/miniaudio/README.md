# miniaudio

This directory contains the [miniaudio](https://github.com/mackron/miniaudio) header-only audio library.

## About miniaudio

- **Single Header**: Everything in one file (~4MB)
- **Zero Dependencies**: No external libraries needed
- **Cross-Platform**: Windows (WASAPI/DirectSound), Linux (ALSA/PulseAudio), macOS (CoreAudio)
- **License**: MIT / Public Domain
- **Version**: Latest from master branch

## Automatic Download

The `miniaudio.h` file is automatically downloaded by CMake during configuration:

```cmake
# In cmake/dependencies.cmake
file(DOWNLOAD
    "https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h"
    "${CMAKE_SOURCE_DIR}/external/miniaudio/miniaudio.h"
)
```

## Manual Download

If automatic download fails (firewall, no internet, etc.):

```powershell
# PowerShell (Windows)
Invoke-WebRequest -Uri "https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h" `
    -OutFile "external/miniaudio/miniaudio.h"
```

```bash
# Linux/macOS
curl -L -o external/miniaudio/miniaudio.h \
  "https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h"
```

## Verify Download

The file should be approximately 4MB:

```powershell
# PowerShell
Get-Item external/miniaudio/miniaudio.h | Select-Object Length, Name

# Expected output: Length around 4,100,000 bytes
```

## Usage in Jester

miniaudio is used for:
- **Audio Device Enumeration**: List available input/output devices
- **Audio Capture**: Record microphone input for ASR
- **Audio Playback**: Play TTS-generated speech

## Why miniaudio?

Replaced PortAudio and RtAudio because:
- ✅ No CMake build complexity
- ✅ No external dependencies
- ✅ Modern C API
- ✅ Actively maintained (2024)
- ✅ Excellent cross-platform support
- ✅ Works with CMake 4.x

## Documentation

- **Official Site**: https://miniaud.io/
- **GitHub**: https://github.com/mackron/miniaudio
- **API Reference**: See comments in miniaudio.h

## License

miniaudio is dual-licensed under:
- MIT License
- Public Domain (Unlicense)

Choose whichever you prefer. See miniaudio.h header for full license text.
