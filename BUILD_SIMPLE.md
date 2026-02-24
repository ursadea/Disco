# Disco Flight Assistant - Build Guide

## Quick Start

### Using Makefile (Recommended)
Open **x64 Native Tools Command Prompt for VS 2026** and run:
```cmd
nmake voice
cd build\voice_engine\Release
test_e2e_voice.exe
```

### Using PowerShell Scripts
```powershell
.\quick-build.ps1 -Target test_e2e_voice
cd build\voice_engine\Release
.\test_e2e_voice.exe
```

---

## Build System

The project has been simplified:

### Makefile (NMAKE)
- `nmake` - Configure + build
- `nmake voice` - Build voice test
- `nmake clean` - Remove build
- `nmake rebuild` - Clean rebuild
- `nmake deps` - Download voice dependencies

### PowerShell Scripts
- `configure.ps1` - Configure CMake
- `build.ps1` - Build project
- `quick-build.ps1` - All-in-one

---

## Voice Dependencies

Download once:
```cmd
nmake deps
```

Or manually:
```powershell
cd voice_engine
.\scripts\00_download_sherpa.ps1
cd ..
.\voice_engine\scripts\01_download_models.ps1
```

---

## Troubleshooting

### "cmake is not recognized"
Use **x64 Native Tools Command Prompt for VS 2026**

### Missing dependencies
```cmd
nmake deps
```

### Cannot open microphone
1. Close other voice apps
2. Check Windows microphone permissions

---

**Simple: `nmake voice` and you're done!** ✈️
