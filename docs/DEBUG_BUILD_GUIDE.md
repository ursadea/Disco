# Debug Build Configuration Guide

## Overview

The Disco Flight Assistant build system now supports full debug builds alongside release builds. Debug and release configurations can be selected directly from Visual Studio 2026's configuration dropdown and built using the Build menu.

---

## Changes Made

### 1. **CMakePresets.json** — Architecture and Toolset Enforcement

**Problem:** The debug preset was inheriting from the release preset, and neither enforced the x64 Native Tools environment, allowing CMake to be invoked from non-x64 shells and produce poisoned caches with `/machine:X86` linker flags.

**Solution:**
- Removed x86 presets (DCS World requires x64 only)
- Added `toolset: { value: "host=x64", strategy: "external" }` to the base preset so VS always uses the x64 Native Tools environment
- Made `x64-release` inherit directly from `windows-base` instead of `x64-debug`

**Result:** Both debug and release presets now guarantee a clean x64 build environment.

---

### 2. **CMakeLists.txt** — Linker Flag Self-Healing

**Problem:** If a build tree was previously configured from a non-x64 environment, the cache contained `/machine:X86`, causing all subsequent builds to fail with architecture mismatch errors even after switching to the correct environment.

**Solution:** Added a self-healing block immediately after the x64 verification:

```cmake
if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(_lf_corrected FALSE)
    foreach(_lf_var
            CMAKE_EXE_LINKER_FLAGS
            CMAKE_SHARED_LINKER_FLAGS
            CMAKE_MODULE_LINKER_FLAGS)
        if("${${_lf_var}}" MATCHES "/[Mm][Aa][Cc][Hh][Ii][Nn][Ee]:[Xx]86")
            string(REGEX REPLACE
                "/[Mm][Aa][Cc][Hh][Ii][Nn][Ee]:[Xx]86" "/machine:X64"
                _lf_fixed "${${_lf_var}}")
            set(${_lf_var} "${_lf_fixed}" CACHE STRING "" FORCE)
            set(_lf_corrected TRUE)
        endif()
    endforeach()
    if(_lf_corrected)
        message(STATUS "  ✓ Stale /machine:X86 linker flag corrected to /machine:X64")
    endif()
endif()
```

**Result:** Stale caches are automatically corrected on the next configure run, eliminating the need for manual cache deletion.

---

### 3. **CMakeLists.txt** — wxWidgets Subsystem Configuration

**Problem:** The original code used `if(NOT CMAKE_BUILD_TYPE STREQUAL "Debug")` to set `WIN32_EXECUTABLE TRUE` only in release mode, intending to keep a console window open in debug builds for log output. However:
- This breaks wxWidgets builds because wxWidgets provides `WinMain()`, not `main()`, so `/SUBSYSTEM:CONSOLE` causes `LNK2019: unresolved external symbol main`.
- The pattern doesn't work correctly with multi-config generators (e.g., Visual Studio generator with multiple configs).
- Debug builds are fully debuggable via the VS debugger and its Output window without needing a separate console; log files in `bin/logs/` are also always available.

**Solution:** Changed to always use `/SUBSYSTEM:WINDOWS` for wxWidgets targets:

```cmake
# wxWidgets always provides WinMain(), not main(), so /SUBSYSTEM:WINDOWS is
# required for ALL build types — the CRT startup must call WinMainCRTStartup.
set_target_properties(DiscoFlightAssistant PROPERTIES WIN32_EXECUTABLE TRUE)
```

**Result:** Debug builds link correctly and are fully debuggable via Visual Studio's integrated debugger and Output window. This matches the user requirement of *"debug builds should behave similarly to release builds, only producing debug artifacts"*.

---

### 4. **.vs/launch.vs.json** — Debug Launch Configuration

**Problem:** The launch configuration only had `ai_monitor_demo.exe`, so there was no convenient way to start debugging the main application from the VS IDE.

**Solution:** Added `DiscoFlightAssistant.exe` as the first (default) debug target:

```json
{
  "type": "default",
  "project": "CMakeLists.txt",
  "projectTarget": "DiscoFlightAssistant.exe (bin\\DiscoFlightAssistant.exe)",
  "name": "DiscoFlightAssistant (x64 Debug)"
}
```

**Result:** Pressing F5 or using Debug > Start Debugging now attaches to the correct executable.

---

## How to Use Debug Builds in Visual Studio 2026

### Method 1: Using the Configuration Dropdown (Recommended)

1. **Open the solution** in Visual Studio 2026
2. **Select the configuration** from the toolbar dropdown:
   - **x64-Debug** — for debugging (produces `.pdb` files, disables optimizations)
   - **x64-Release** — for release (optimized, no debug symbols)

3. **Build** using any of:
   - **Build > Build Solution** (`Ctrl+Shift+B`)
   - **Build > Rebuild Solution**
   - Right-click the project in Solution Explorer > **Build**

4. **Debug** using:
   - **Debug > Start Debugging** (`F5`) — launches with debugger attached
   - **Debug > Start Without Debugging** (`Ctrl+F5`) — launches without debugger

**Output locations:**
- **Debug:** `out/build/x64-debug/bin/DiscoFlightAssistant.exe` + `.pdb`
- **Release:** `out/build/x64-release/bin/DiscoFlightAssistant.exe` (no `.pdb`)

---

### Method 2: Using CMake Presets from Command Line

#### Configure:
```powershell
cmake --preset x64-debug    # Debug configuration
cmake --preset x64-release  # Release configuration
```

#### Build:
```powershell
cmake --build out/build/x64-debug    # Debug build
cmake --build out/build/x64-release  # Release build
```

#### Run:
```powershell
out/build/x64-debug/bin/DiscoFlightAssistant.exe
out/build/x64-release/bin/DiscoFlightAssistant.exe
```

---

## Debug Build Characteristics

| Feature | Debug Build | Release Build |
|---------|------------|---------------|
| **Optimizations** | Disabled (`/Od`) | Enabled (`/O2`) |
| **Debug symbols** | Full (`.pdb` with Edit and Continue) | None (or minimal if RelWithDebInfo) |
| **Runtime checks** | Enabled (`/RTC1`) | Disabled |
| **Incremental linking** | Enabled (`/INCREMENTAL`) | Disabled (`/INCREMENTAL:NO`) |
| **CRT library** | `wxbase32ud.lib` (debug CRT) | `wxbase32u.lib` (release CRT) |
| **Subsystem** | `/SUBSYSTEM:WINDOWS` (GUI) | `/SUBSYSTEM:WINDOWS` (GUI) |
| **Output directory** | `out/build/x64-debug/bin/` | `out/build/x64-release/bin/` |

Both configurations produce GUI executables (no console window) because wxWidgets requires `WinMain()` instead of `main()`. Debug output is available via:
- Visual Studio's **Output window** (Debug > Windows > Output)
- Log files in `bin/logs/` (both debug and release)

---

## Debugging Tips

### Breakpoints
- Set breakpoints normally (`F9` on a line, or click in the left margin)
- Breakpoints work in both debug and release builds, but release optimizations may cause the debugger to skip lines or show incorrect variable values

### Watch Variables
- Add variables to the **Watch window** (Debug > Windows > Watch)
- Hover over variables to see their current values
- Use the **Autos** and **Locals** windows for automatic variable tracking

### Call Stack
- View the call stack (Debug > Windows > Call Stack, or `Ctrl+Alt+C`)
- Double-click a frame to jump to that location in the source

### Output Window
- View debug messages (Debug > Windows > Output, or `Ctrl+Alt+O`)
- Switch between different output sources using the "Show output from:" dropdown

### Hot Reload (Edit and Continue)
- Enabled automatically for debug builds via `CMAKE_MSVC_DEBUG_INFORMATION_FORMAT`
- Edit code while debugging, then continue execution to see changes without restarting

---

## Troubleshooting

### "Cannot find or open the PDB file"
**Cause:** The `.pdb` file is missing or from a different build.  
**Solution:** Rebuild the debug configuration (`Build > Rebuild Solution`).

### "DiscoFlightAssistant.exe has triggered a breakpoint"
**Cause:** Runtime check failure (buffer overrun, stack corruption, etc.).  
**Solution:** Check the Output window for details. Common causes:
- Uninitialized variables
- Buffer overruns
- Use-after-free

### "Breakpoint will not currently be hit. No symbols have been loaded."
**Cause:** The `.pdb` file doesn't match the executable, or the code hasn't been compiled into the current build.  
**Solution:**
1. Verify you're running the debug build (not release)
2. Rebuild the project
3. Check that the source file is included in `CMakeLists.txt`

### "The application was unable to start correctly (0xc000007b)"
**Cause:** Architecture mismatch — x86 DLLs loaded into x64 process (or vice versa).  
**Solution:** This should no longer occur after the x64 enforcement changes. If it does:
1. Delete the build cache: `Remove-Item out/build/x64-debug/CMakeCache.txt`
2. Reconfigure: `cmake --preset x64-debug`
3. Rebuild: `cmake --build out/build/x64-debug`

---

## Switching Between Configurations

Visual Studio 2026 **does not** require a full rebuild when switching between debug and release — each configuration has its own build tree:
- `out/build/x64-debug/` — debug artifacts
- `out/build/x64-release/` — release artifacts

Simply select the desired configuration from the dropdown and build. The first build of each configuration will be a full build; subsequent builds are incremental.

---

## Summary

The build system now fully supports debug and release configurations selectable from the Visual Studio IDE. Debug builds behave identically to release builds in terms of window behavior and output locations, differing only in the presence of debug symbols, disabled optimizations, and runtime checks. Both configurations produce GUI executables that are debuggable via Visual Studio's integrated tools.
