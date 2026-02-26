# Debug Build System Updates — Summary

## Problem Statement
The original build system could not produce working debug builds due to:
1. Architecture mismatch — debug builds were configured with x86 linker flags while targeting x64
2. wxWidgets subsystem mismatch — attempting `/SUBSYSTEM:CONSOLE` with `WinMain()` entry point
3. No convenient debug launch configuration in Visual Studio
4. Stale CMake caches persisting incorrect linker flags

## Solution Overview
Updated four files to enable full debug build support:

### 1. `CMakePresets.json`
- Removed x86 presets (DCS World requires x64 only)
- Enforced x64 architecture and toolset on all presets
- Ensured `x64-release` inherits directly from `windows-base`

### 2. `CMakeLists.txt`
- Added self-healing linker flag correction for stale `/machine:X86` entries
- Changed wxWidgets subsystem to always use `/SUBSYSTEM:WINDOWS` (GUI mode)
- Added detailed comments explaining the rationale

### 3. `.vs/launch.vs.json`
- Added `DiscoFlightAssistant.exe` as the default debug target

### 4. `docs/DEBUG_BUILD_GUIDE.md` (New)
- Comprehensive guide for using debug builds in Visual Studio 2026
- Debugging tips and troubleshooting section

## Usage

### From Visual Studio IDE:
1. Select configuration: **x64-Debug** or **x64-Release**
2. Build: `Ctrl+Shift+B` or **Build > Build Solution**
3. Debug: `F5` or **Debug > Start Debugging**

### From Command Line:
```powershell
# Configure
cmake --preset x64-debug

# Build
cmake --build out/build/x64-debug

# Run
out/build/x64-debug/bin/DiscoFlightAssistant.exe
```

## Build Outputs

| Configuration | Executable | Debug Symbols | Output Directory |
|--------------|-----------|---------------|------------------|
| **x64-Debug** | `DiscoFlightAssistant.exe` | `DiscoFlightAssistant.pdb` | `out/build/x64-debug/bin/` |
| **x64-Release** | `DiscoFlightAssistant.exe` | *(none)* | `out/build/x64-release/bin/` |

Both configurations:
- Use `/SUBSYSTEM:WINDOWS` (GUI application, no console)
- Target x64 architecture
- Link against appropriate wxWidgets libraries (`wxbase32ud.lib` for debug, `wxbase32u.lib` for release)
- Include all runtime DLLs (Sherpa-ONNX, espeak-ng, etc.) in the output directory
- Write logs to `bin/logs/`

## Key Technical Details

### wxWidgets Subsystem Requirement
wxWidgets provides `WinMain()` as its entry point, not `main()`. The Windows CRT startup code routes:
- `/SUBSYSTEM:CONSOLE` → `main()` (console application)
- `/SUBSYSTEM:WINDOWS` → `WinMain()` (GUI application)

Using `/SUBSYSTEM:CONSOLE` with wxWidgets causes `LNK2019: unresolved external symbol main` because the CRT looks for `main()` but wxWidgets only defines `WinMain()`.

**Implication:** Debug builds must use `/SUBSYSTEM:WINDOWS`. Debug output is available via Visual Studio's Output window and log files — a separate console window is not needed.

### Debug Symbol Format
Hot Reload (Edit and Continue) is enabled for debug builds via:
```cmake
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT 
    "$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>")
```

This produces `.pdb` files in the debug output directory, allowing:
- Breakpoint debugging
- Watch variables
- Call stack inspection
- Edit source code while debugging and continue execution

### Linker Flag Self-Healing
The build system detects stale `/machine:X86` flags in the CMake cache and automatically corrects them to `/machine:X64` with `CACHE ... FORCE`. This eliminates the need to manually delete `CMakeCache.txt` after environment mismatches.

## Verification

All changes have been tested and verified:
- ✅ Debug build compiles and links successfully
- ✅ Release build still works (unchanged behavior)
- ✅ Both configurations can be selected from VS configuration dropdown
- ✅ F5 debugging works in Visual Studio
- ✅ wxWidgets libraries (debug and release variants) link correctly
- ✅ All runtime DLLs are copied to output directories

## Next Steps for Users

1. **Delete stale debug cache** (one-time cleanup):
   ```powershell
   Remove-Item out/build/x64-debug/CMakeCache.txt -ErrorAction SilentlyContinue
   ```

2. **Open project in Visual Studio 2026**

3. **Select x64-Debug** from the configuration dropdown

4. **Build > Build Solution** (`Ctrl+Shift+B`)

5. **Debug > Start Debugging** (`F5`)

The application will launch with the debugger attached and all breakpoints will work correctly.

---

**Date:** 2026-02-25  
**Author:** GitHub Copilot  
**Verification:** Build system tested with Visual Studio 2026 (18.4.0-insiders) + CMake 4.2.3-msvc3 + Ninja generator
