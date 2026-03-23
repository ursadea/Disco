# Disco Flight Assistant — Installer & Uninstaller Status Report

**Date:** 2026-03-22  
**Scope:** `DiscoInstaller/` directory — all source, CMake, staging, and runtime analysis  
**Build analyzed:** `x64-debug` (Ninja, MSVC, C++20)

---

## Executive Summary

The installer and uninstaller compile successfully and produce valid executables. However, **the installer cannot launch on any machine** due to missing wxWidgets runtime DLLs — confirmed as the root cause of the reported error dialog. A second critical defect means that even if the installer launches, **DCS World will silently fail to load the Disco export script** because the required Lua files are never deployed to the correct location. Five additional issues of lower severity are documented below.

---

## Issue Inventory

### CRITICAL-01 — wxWidgets DLLs Never Copied to Build Output  
**Severity:** Critical — Installer and uninstaller cannot start  
**Error message:** `"The code execution cannot proceed because wxmsw32ud_core_vc14x_x64.dll was not found"`  
**Root cause:**  
`DiscoInstaller.exe` and `DiscoUninstaller.exe` are placed in `out/build/x64-debug/bin/` by the inherited `CMAKE_RUNTIME_OUTPUT_DIRECTORY`. The three wxWidgets DLLs they depend on live in `third_party/wxWidgets/lib/vc14x_x64_dll/` but **no CMake command copies them to `bin/`**.  
The root `CMakeLists.txt` copies Sherpa-ONNX DLLs via a POST_BUILD loop. An equivalent loop for wxWidgets DLLs is completely absent — from both the root and `DiscoInstaller/CMakeLists.txt`.

**DLLs required at runtime (debug build):**
- `wxbase32ud_vc14x_x64.dll`
- `wxmsw32ud_core_vc14x_x64.dll`
- `wxmsw32ud_adv_vc14x_x64.dll`

**DLLs required at runtime (release build):**
- `wxbase32u_vc14x_x64.dll`
- `wxmsw32u_core_vc14x_x64.dll`
- `wxmsw32u_adv_vc14x_x64.dll`

**Affected files:** `DiscoInstaller/CMakeLists.txt`

---

### CRITICAL-02 — Release wxWidgets DLLs Are Completely Missing  
**Severity:** Critical — Release builds of DiscoInstaller/DiscoUninstaller cannot run  
**Root cause:**  
The `cmake/DownloadAndBuildWxWidgets.cmake` script downloads only `wxMSW-3.2.6_vc14x_x64_Dev.7z`. The Dev package contains:
- All debug DLLs (`wxmsw32ud_*.dll`) ✓
- All import `.lib` files for both debug and release ✓  
- **No release DLLs** (`wxmsw32u_*.dll`) ✗

The release DLLs are shipped in a separate package: `wxMSW-3.2.6_vc14x_x64_ReleaseDLL.7z`. This package is never downloaded, so release builds of the installer and uninstaller fail immediately at the OS loader level.

**Verified:** `third_party/wxWidgets/lib/vc14x_x64_dll/wxmsw32u_core_vc14x_x64.dll` — **absent**.  
`wxbase32u_vc14x_x64.dll` is present because it is included in the Dev package as an exception, but all `wxmsw32u_*` DLLs are absent.

**Affected files:** `cmake/DownloadAndBuildWxWidgets.cmake`

---

### CRITICAL-03 — wxWidgets DLLs Not Staged in Installer Payload  
**Severity:** Critical — Even if the installer launches, installed users would get the same crash  
**Root cause:**  
The payload staging step in `DiscoInstaller/CMakeLists.txt` (Step 2, lines 232–270) explicitly copies: `DiscoFlightAssistant.exe`, `DiscoUninstaller.exe`, Sherpa DLLs, eSpeak DLL, `cargs.dll`, `data/`, and `app_icon.ico`. 

**wxWidgets DLLs are never added to the staging commands.** When a user runs the installed `DiscoUninstaller.exe` from `C:\Program Files\Disco Flight Assistant\bin\`, the wx DLLs will not be present alongside it.

**Confirmed by inspecting:** `out/build/x64-debug/DiscoInstaller/staging/bin/` — no `wx*.dll` files present.

**Affected files:** `DiscoInstaller/CMakeLists.txt` (staging step 2 commands)

---

### MAJOR-01 — DCS Lua Scripts Never Deployed to Saved Games  
**Severity:** Major — DCS integration is wired but silently non-functional  
**Root cause:**  
`ExportLuaEditor::GenerateDiscoEntry()` writes this entry into `Export.lua`:
```lua
dofile(lfs.writedir() .. "Scripts\\Disco\\DiscoExport.lua")
```
This means DCS will look for `DiscoExport.lua` at:
```
%USERPROFILE%\Saved Games\DCS\Scripts\Disco\DiscoExport.lua
```
`DiscoArguments.lua` (required by `DiscoExport.lua` at line 63) is expected at:
```
%USERPROFILE%\Saved Games\DCS\Scripts\Disco\DiscoArguments.lua
```

**`DCSIntegration::RunInstall()` only modifies `Export.lua` — it never creates the `Scripts\Disco\` directory or copies either Lua file there.** Both files exist in the source tree at `dcs_scripts/Disco/`, but the installer makes no attempt to deploy them.

**Result:** DCS loads the modified `Export.lua`, attempts `dofile(...)`, fails silently (the `pcall` wrapper suppresses the error), and Disco does not function.

**Affected files:** `DiscoInstaller/installer/dcs/DCSIntegration.cpp`

---

### MAJOR-02 — DiscoExport.lua Staged to Wrong Location  
**Severity:** Major — staging layout is misleading and incorrect  
**Root cause:**  
The CMake staging step copies `DiscoExport.lua` to `staging/bin/DiscoExport.lua` (line 235 of `DiscoInstaller/CMakeLists.txt`). After installation, this places it at:
```
<install_path>\bin\DiscoExport.lua
```
This location is never read by DCS or by the application. The correct deployment target is `Saved Games\DCS\Scripts\Disco\DiscoExport.lua` (handled dynamically at install time by `DCSIntegration`, once MAJOR-01 is fixed). Having the file in `bin/` is both misleading and wastes payload space.

Additionally, `DiscoArguments.lua` (at `dcs_scripts/Disco/DiscoArguments.lua`) is **never staged at all** in the current payload. It must be available to `DCSIntegration` at runtime to deploy it alongside `DiscoExport.lua`.

**Affected files:** `DiscoInstaller/CMakeLists.txt` (staging step 2), `DiscoInstaller/installer/dcs/DCSIntegration.cpp`

---

### MINOR-01 — InstallerTests Target Missing miniz Include Directory  
**Severity:** Minor — build failure if `DISCO_BUILD_INSTALLER_TESTS=ON`  
**Root cause:**  
The `InstallerTests` target in `DiscoInstaller/CMakeLists.txt` (lines 451–480) includes `${SHARED_ENGINE_SOURCES}` which includes `../external/miniz/miniz.c`. However, the `target_include_directories` for `InstallerTests` only lists `${CMAKE_CURRENT_SOURCE_DIR}/installer` — the `../external/miniz` include path is missing. This means `PayloadExtractor.cpp` (which `#include "miniz.h"`) will fail to compile in the test target.

**Affected files:** `DiscoInstaller/CMakeLists.txt` (lines 462–464)

---

### MINOR-02 — installer.rc Contains Placeholder Company Name  
**Severity:** Minor — cosmetic; shows in Windows file properties  
**Root cause:**  
`DiscoInstaller/installer/installer.rc` line 20:
```
VALUE "CompanyName", "Your Name or Organization"
```
This placeholder string is visible in Windows Explorer file properties and in the UAC elevation prompt. It should be updated to the actual project name.

**Affected files:** `DiscoInstaller/installer/installer.rc`

---

### MINOR-03 — DiscoUninstaller Has No Application Icon  
**Severity:** Minor — cosmetic; uninstaller appears with a blank icon  
**Root cause:**  
`DiscoInstaller/uninstaller/uninstaller.rc` has the icon resource entry commented out:
```
// IDI_ICON ICON "resources/uninstaller_icon.ico"
```
The comment notes it is a placeholder. No `resources/uninstaller_icon.ico` file exists in `DiscoInstaller/uninstaller/`. The uninstaller appears with a default blank icon in the taskbar and Start Menu.

**Affected files:** `DiscoInstaller/uninstaller/uninstaller.rc`

---

## Fix Implementation Plan

### Fix 1 — Download Release wxWidgets DLLs  
**Addresses:** CRITICAL-02  
**File:** `cmake/DownloadAndBuildWxWidgets.cmake`

Add a third download block after the existing Dev package block to fetch `wxMSW-3.2.6_vc14x_x64_ReleaseDLL.7z`. Use a separate archive cache file and a separate extraction guard. The release package extracts into the same `lib/vc14x_x64_dll/` directory as the Dev package, so no path changes are needed elsewhere.

```
URL: https://github.com/wxWidgets/wxWidgets/releases/download/v3.2.6/wxMSW-3.2.6_vc14x_x64_ReleaseDLL.7z
Archive cache: third_party/wxMSW-3.2.6_vc14x_x64_ReleaseDLL.7z
Guard file: third_party/wxWidgets/lib/vc14x_x64_dll/wxmsw32u_core_vc14x_x64.dll
```

---

### Fix 2 — Copy wxWidgets DLLs to Build Output bin/  
**Addresses:** CRITICAL-01  
**File:** `DiscoInstaller/CMakeLists.txt`

Add a POST_BUILD command on both `DiscoInstaller` and `DiscoUninstaller` that copies the three configuration-appropriate wxWidgets DLLs to `${CMAKE_RUNTIME_OUTPUT_DIRECTORY}`. Use a generator expression to select the correct debug/release DLL names:

```cmake
set(_WX_DLL_NAMES
    "wxbase32u$<$<CONFIG:Debug>:d>_vc14x_x64.dll"
    "wxmsw32u$<$<CONFIG:Debug>:d>_core_vc14x_x64.dll"
    "wxmsw32u$<$<CONFIG:Debug>:d>_adv_vc14x_x64.dll"
)
foreach(_dll IN LISTS _WX_DLL_NAMES)
    add_custom_command(TARGET DiscoInstaller POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${wxWidgets_LIB_DIR}/${_dll}"
            "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${_dll}"
    )
endforeach()
```
Apply the same block for `DiscoUninstaller`.

---

### Fix 3 — Stage wxWidgets DLLs in Installer Payload  
**Addresses:** CRITICAL-03  
**File:** `DiscoInstaller/CMakeLists.txt` (staging step 2, `_installer_stage_file_commands`)

Append three additional `copy_if_different` commands to `_installer_stage_file_commands` to copy the three wx DLLs from `wxWidgets_LIB_DIR` into `staging/bin/`. At configure time, the build type is known, so use `CMAKE_BUILD_TYPE` to select the correct DLL names (or copy both debug and release, since only one set will exist on disk at a time):

```cmake
list(APPEND _installer_stage_file_commands
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${wxWidgets_LIB_DIR}/wxbase32u$<$<CONFIG:Debug>:d>_vc14x_x64.dll"
        "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/wxbase32u$<$<CONFIG:Debug>:d>_vc14x_x64.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${wxWidgets_LIB_DIR}/wxmsw32u$<$<CONFIG:Debug>:d>_core_vc14x_x64.dll"
        "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/wxmsw32u$<$<CONFIG:Debug>:d>_core_vc14x_x64.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${wxWidgets_LIB_DIR}/wxmsw32u$<$<CONFIG:Debug>:d>_adv_vc14x_x64.dll"
        "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/wxmsw32u$<$<CONFIG:Debug>:d>_adv_vc14x_x64.dll"
)
```

---

### Fix 4 — Deploy Lua Scripts to Saved Games in DCSIntegration  
**Addresses:** MAJOR-01, MAJOR-02  
**Files:** `DiscoInstaller/installer/dcs/DCSIntegration.cpp`, `DiscoInstaller/CMakeLists.txt`

**Part A — CMakeLists.txt staging:**  
- Remove the `DiscoExport.lua` copy to `staging/bin/` (line 235 — wrong location).  
- Instead, add both `DiscoExport.lua` and `DiscoArguments.lua` to a new `staging/dcs_scripts/` subdirectory so `DCSIntegration` can find them relative to the payload extraction root at runtime.

```cmake
# In STEP 1 — create staging/dcs_scripts/ directory:
COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/staging/dcs_scripts

# In STEP 2 — copy Lua files:
COMMAND ${CMAKE_COMMAND} -E copy
    ${CMAKE_SOURCE_DIR}/dcs_scripts/Disco/DiscoExport.lua
    ${CMAKE_CURRENT_BINARY_DIR}/staging/dcs_scripts/DiscoExport.lua
COMMAND ${CMAKE_COMMAND} -E copy
    ${CMAKE_SOURCE_DIR}/dcs_scripts/Disco/DiscoArguments.lua
    ${CMAKE_CURRENT_BINARY_DIR}/staging/dcs_scripts/DiscoArguments.lua
```

Add `${CMAKE_SOURCE_DIR}/dcs_scripts/Disco/DiscoArguments.lua` to `_installer_stage_file_depends`.

**Part B — DCSIntegration.cpp:**  
After the `editor.Install(exportLuaPath, ...)` call, add a step that:
1. Creates the `Scripts\Disco\` subdirectory inside `savedGamesPath`.
2. Copies `DiscoExport.lua` from the extracted payload's `dcs_scripts/` subdirectory to `Scripts\Disco\DiscoExport.lua`.
3. Copies `DiscoArguments.lua` from the payload to `Scripts\Disco\DiscoArguments.lua`.
4. Logs both copied files via `logger.LogInstalledFile(...)` so the uninstaller will clean them up.
5. Adds a rollback lambda that deletes the `Scripts\Disco\` directory contents.

The payload extraction root is already available in `InstallEngine::RunFileInstallation()` as `payloadRoot`. Pass it through `InstallerConfig` or as a parameter to `DCSIntegration::RunInstall()`. The cleanest approach is to add a `std::wstring payloadRoot` field to `InstallerConfig` that `RunFileInstallation()` fills in immediately after extraction, so `RunDCSIntegration()` (called next) can read it.

---

### Fix 5 — Add miniz Include Directory to InstallerTests  
**Addresses:** MINOR-01  
**File:** `DiscoInstaller/CMakeLists.txt` (lines 462–464)

Add `${CMAKE_CURRENT_SOURCE_DIR}/../external/miniz` to the `target_include_directories` call for `InstallerTests`:

```cmake
target_include_directories(InstallerTests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/installer
    ${CMAKE_CURRENT_SOURCE_DIR}/../external/miniz
)
```

---

### Fix 6 — Update installer.rc CompanyName  
**Addresses:** MINOR-02  
**File:** `DiscoInstaller/installer/installer.rc`

Replace:
```
VALUE "CompanyName", "Your Name or Organization"
```
With:
```
VALUE "CompanyName", "Disco Flight Assistant"
```

---

### Fix 7 — Add Uninstaller Icon  
**Addresses:** MINOR-03  
**Files:** `DiscoInstaller/uninstaller/uninstaller.rc`, icon file

Copy `DiscoInstaller/installer/resources/installer_icon.ico` to `DiscoInstaller/uninstaller/resources/uninstaller_icon.ico` (create the `resources/` subdirectory). Uncomment and correct the icon line in `uninstaller.rc`:

```rc
IDI_ICON ICON "resources/uninstaller_icon.ico"
```

---

## Implementation Order

| Priority | Fix | Severity | Risk |
|----------|-----|----------|------|
| 1 | Fix 1 — Download release wxWidgets DLLs | Critical | Low — additive CMake change |
| 2 | Fix 2 — Copy wx DLLs to build output bin/ | Critical | Low — POST_BUILD copy commands |
| 3 | Fix 3 — Stage wx DLLs in payload | Critical | Low — additive staging commands |
| 4 | Fix 4 — Deploy Lua scripts to Saved Games | Major | Medium — touches DCSIntegration logic and staging |
| 5 | Fix 5 — InstallerTests miniz include | Minor | Trivial |
| 6 | Fix 6 — CompanyName placeholder | Minor | Trivial |
| 7 | Fix 7 — Uninstaller icon | Minor | Trivial |

---

## Non-Issues (Investigated, Cleared)

- **Resource ID mismatch (IDR_PAYLOAD):** Initially appeared suspicious — `resource.h` defines `IDR_PAYLOAD=101` while `installer.rc` writes `IDR_PAYLOAD 256 "payload.zip"`. After analysis: `rc.exe` preprocesses with `/I installer/` so `IDR_PAYLOAD` expands to `101`. The `256` is the *type* field, matching `MAKEINTRESOURCEW(256)` used in `PayloadExtractor.cpp`. IDs are consistent.

- **`shlwapi.lib` not in `target_link_libraries`:** Used across 7 source files via `#pragma comment(lib, "shlwapi.lib")`. This is sufficient with MSVC — the linker reads these directives from the object files. Not adding it explicitly to CMakeLists is a minor style deviation but not a defect.

- **`#pragma comment(lib, "ole32.lib")` in FirewallManager.cpp:** Already listed in `target_link_libraries`. The pragma is redundant but harmless.

- **All source files referenced in CMakeLists exist on disk:** Verified — no missing source files under `DiscoInstaller/`.

- **`install_log.json` discovery chain in UninstallerApp:** Correctly checks registry → default path → exe-relative path. No issue.

- **`PayloadExtractor` temp directory naming:** Uses `GetTickCount64()` for uniqueness with 10-attempt retry. Sufficient for installer scenarios.
