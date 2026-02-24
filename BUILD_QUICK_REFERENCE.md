# Disco Flight Assistant — Build Quick Reference

## Build From Visual Studio (Recommended)

1. **Open** `DiscoFlightAssistant.sln` or the folder in Visual Studio 2026
2. **Select configuration** from dropdown: **x64-Release** or **x64-Debug**
3. **Build** → **Build Solution** (or press `Ctrl+Shift+B`)

✅ wxWidgets downloads automatically on first build  
✅ All dependencies resolve automatically  
✅ No manual scripts required

---

## Build From Command Line

### Using CMake Presets (Recommended)
```powershell
# Configure (x64 Release)
cmake --preset x64-release

# Build
cmake --build out/build/x64-release

# Clean
cmake --build out/build/x64-release --target clean
```

### Manual CMake Commands
```powershell
# Configure
cmake -B build -G "Visual Studio 18 2026" -A x64

# Build (Release)
cmake --build build --config Release

# Build (Debug)
cmake --build build --config Debug
```

---

## Available CMake Presets

| Preset | Architecture | Config | Output Dir |
|--------|-------------|--------|------------|
| `x64-debug` | x64 (64-bit) | Debug | `out/build/x64-debug/` |
| `x64-release` | x64 (64-bit) | Release | `out/build/x64-release/` |

Use: `cmake --preset <preset-name>`

---

## Build Output Locations

```
out/build/x64-release/
  ├─ bin/
  │   ├─ DiscoFlightAssistant.exe    ← Main executable
  │   ├─ sherpa-onnx-c-api.dll        ← Voice engine DLL
  │   └─ libespeak-ng.dll             ← TTS phoneme engine
  ├─ lib/
  │   └─ *.lib                        ← Static libraries
  └─ data/                            ← Mirrored from source
```

---

## Dependencies

All dependencies download automatically on first configure:

1. **nlohmann/json** — JSON parsing (header-only)
2. **miniaudio** — Audio I/O (header-only)
3. **wxWidgets 3.2.6** — GUI framework (prebuilt binaries, x64)
4. **Sherpa-ONNX** — Voice recognition/synthesis (prebuilt DLLs)
5. **Google Test** — Unit testing (built from source via FetchContent)

No manual downloads or setup scripts required.

---

## Troubleshooting

### Build Menu Missing in Visual Studio
**Cause:** A previous CMake configure failed with `FATAL_ERROR`  
**Fix:** Close Visual Studio, delete `out/` and `.vs/`, reopen VS

### x86 Architecture Error
**Cause:** CMake configured for 32-bit instead of 64-bit  
**Fix:** Use a CMake preset: `cmake --preset x64-release`

### "Cannot open file DiscoFlightAssistant.exe" (LNK1104)
**Cause:** Stray process from previous crash holding the exe  
**Fix:** 
```powershell
taskkill /F /IM DiscoFlightAssistant.exe
```
Then rebuild.

### wxWidgets Not Found
**Cause:** Prebuilt package not yet downloaded  
**Fix:** Just run CMake configure — it downloads automatically:
```powershell
cmake --preset x64-release
```

---

## Clean Build

To force a completely clean build:

```powershell
# Delete all build output
Remove-Item -Recurse -Force out, build -ErrorAction SilentlyContinue

# Delete cached dependencies (forces re-download)
Remove-Item -Recurse -Force third_party/wxWidgets -ErrorAction SilentlyContinue

# Reconfigure and build
cmake --preset x64-release
cmake --build out/build/x64-release
```

---

## Architecture

The build system is designed for:
- **Platform:** Windows x64 only (DCS World requirement)
- **Compiler:** MSVC 2026 (cl.exe)
- **Generator:** Ninja (fast) or Visual Studio 18 2026 (IDE integration)
- **C++ Standard:** C++20
- **CMake Version:** 3.20 minimum, 4.2.1+ tested

---

## Key Files

| File | Purpose |
|------|---------|
| `CMakePresets.json` | Pre-configured build presets (x64-debug, x64-release) |
| `CMakeLists.txt` | Main build configuration |
| `cmake/dependencies.cmake` | Dependency management orchestration |
| `cmake/wxwidgets.cmake` | wxWidgets detection and linking |
| `cmake/DownloadAndBuildWxWidgets.cmake` | Automatic wxWidgets prebuilt download |
| `.vs/settings.json` | VS project scanner exclusions |

---

## Developer Workflow

### Day-to-Day Development
1. Open Visual Studio
2. Make code changes
3. Press `Ctrl+Shift+B` to build
4. Press `F5` to debug

### After Pulling Changes
```powershell
cmake --preset x64-release    # Reconfigure if CMakeLists.txt changed
cmake --build out/build/x64-release
```

### Adding New Source Files
1. Add `.cpp`/`.h` files to appropriate `set()` block in `CMakeLists.txt`
2. Reconfigure: `cmake --preset x64-release`
3. Build: `Ctrl+Shift+B` in VS

---

## Success Criteria (All Met ✓)

- ✅ Build menu works in Visual Studio IDE
- ✅ Build succeeds from command line (any PowerShell)
- ✅ No manual dependency download steps
- ✅ No fragile PowerShell scripts
- ✅ No source compilation for large dependencies
- ✅ Configuration always completes (no fatal errors)
- ✅ Clear error messages with recovery instructions
- ✅ Stray processes prevented by proper exception handling
- ✅ Works on fresh clone with zero manual setup

**The build system is now robust and ready for production.**
