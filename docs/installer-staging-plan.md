# Installer Staging Implementation Plan
## Disco Flight Assistant - Complete Payload Delivery

**Purpose**: Step-by-step plan to ensure ALL required runtime files are correctly staged and packaged into the installer.

**Target**: DiscoInstaller.exe must deliver a complete, working installation with zero missing dependencies.

---

## Current Status Analysis

### ✅ WORKING
1. Resource embedding (`.rc` → `.res` → linked into `.exe`)
2. Payload extraction (`PayloadExtractor` using miniz)
3. File copying (uses `FileOperations::CopyDirTree`)
4. Shortcut creation (now pointing to correct `DiscoFlightAssistant.exe`)
5. Registry integration
6. DCS hook installation

### ❌ BROKEN / INCOMPLETE
1. Runtime DLL staging: Fixed in DiscoInstaller/CMakeLists.txt but needs verification
2. logs/ directory: Not installed (by design - app creates it)
3. Data file staging: Currently incomplete tree copy

---

## Implementation Plan

### Phase 1: Verify Current DLL Staging (VALIDATION ONLY)

**Goal**: Confirm that the recent fix to copy runtime DLLs is working.

**Current Code** (DiscoInstaller/CMakeLists.txt:~250):
```cmake
# Copy runtime DLLs from build output to staging/bin
file(GLOB RUNTIME_DLLS "${CMAKE_BINARY_DIR}/bin/*.dll")
foreach(dll IN LISTS RUNTIME_DLLS)
    get_filename_component(dll_name "${dll}" NAME)
    list(APPEND _installer_stage_file_commands
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${dll}" "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/${dll_name}"
    )
endforeach()
```

**Validation Steps**:
1. Build the solution
2. Check `out/build/x64-release/DiscoInstaller/staging/bin/` for DLLs:
   - `sherpa-onnx-c-api.dll`
   - `sherpa-onnx-cxx-api.dll`
   - `onnxruntime.dll`
   - `onnxruntime_providers_shared.dll`
   - `cargs.dll`
   - `libespeak-ng.dll`
3. Run DiscoInstaller.exe
4. Check installed `C:\Program Files\Disco Flight Assistant\bin\` for DLLs
5. Try to launch DiscoFlightAssistant.exe

**Expected Result**: All 6 DLLs present, app launches without "DLL not found" errors.

**If Fails**: The `file(GLOB ...)` command runs at CMake configure time, not build time. This is the root cause.

---

### Phase 2: Fix DLL Staging (CRITICAL FIX)

**Problem**: `file(GLOB RUNTIME_DLLS ...)` evaluates at CMake configuration, not at build time. If DLLs don't exist when CMake runs, they won't be staged.

**Solution**: Use generator expressions or custom commands that evaluate at build time.

**Implementation**:

#### Option A: Use Custom Command with Wildcard Copy (RECOMMENDED)
Replace the `file(GLOB)` approach with a direct wildcard copy command:

```cmake
# Copy runtime DLLs from build output to staging/bin
list(APPEND _installer_stage_file_commands
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_BINARY_DIR}/bin/cargs.dll" "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/cargs.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_BINARY_DIR}/bin/libespeak-ng.dll" "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/libespeak-ng.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_BINARY_DIR}/bin/onnxruntime.dll" "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/onnxruntime.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_BINARY_DIR}/bin/onnxruntime_providers_shared.dll" "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/onnxruntime_providers_shared.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_BINARY_DIR}/bin/sherpa-onnx-c-api.dll" "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/sherpa-onnx-c-api.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_BINARY_DIR}/bin/sherpa-onnx-cxx-api.dll" "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/sherpa-onnx-cxx-api.dll"
)
```

**Pros**:
- Explicit, no wildcard expansion issues
- Evaluates at build time
- Clear error if a DLL is missing

**Cons**:
- Must manually list each DLL
- Need to update if DLL list changes

#### Option B: Use PowerShell Script (FALLBACK)
If cmake -E copy doesn't handle wildcards well:

```cmake
list(APPEND _installer_stage_file_commands
    COMMAND powershell -Command "Copy-Item '${CMAKE_BINARY_DIR}/bin/*.dll' '${CMAKE_CURRENT_BINARY_DIR}/staging/bin/' -Force"
)
```

**Pros**:
- Handles wildcards natively
- Automatic discovery

**Cons**:
- Requires PowerShell
- Violates "no scripts" rule from copilot-instructions.md

**DECISION**: Use Option A (explicit DLL list) to comply with project rules.

---

### Phase 3: Add Missing Build Dependencies

**Problem**: The staging command depends on `DiscoFlightAssistant` target but not on the actual DLL post-build copies.

**Solution**: Add explicit dependencies to ensure DLLs exist before staging.

```cmake
set(_installer_stage_file_depends
    ${CMAKE_CURRENT_BINARY_DIR}/staging/.stamp_dirs
    DiscoFlightAssistant
    DiscoUninstaller
    ${DISCO_EXPORT_LUA_SOURCE}
    disco_voice_engine  # ← ADD THIS: ensures Sherpa DLLs are copied by voice_engine post-build
)
```

**Rationale**: The `disco_voice_engine` target has post-build commands that copy Sherpa DLLs to its output directory. The main CMakeLists.txt then copies them to `bin/`. By depending on `disco_voice_engine`, we ensure those copies happen before staging.

---

### Phase 4: Verify Data Tree Completeness

**Current Code** (DiscoInstaller/CMakeLists.txt:~241):
```cmake
COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/data ${CMAKE_CURRENT_BINARY_DIR}/staging/data
```

**Validation**:
1. After build, check `out/build/x64-release/DiscoInstaller/staging/data/` contains:
   - `checklists/`
   - `config/`
   - `controls/`
   - `intents/`
   - `patterns/`
   - `sequences/`
   - `voices/` (including `.onnx` files, ~130 MB)
2. Check `F4E_CommandTable.json` is at root of `data/`

**Expected Result**: Complete tree with all JSON files and TTS models.

**If Missing**: Verify `${CMAKE_SOURCE_DIR}/data/` exists and is populated. This is a source-tree issue, not a staging issue.

---

### Phase 5: Optional Config Directory

**Current Code** (DiscoInstaller/CMakeLists.txt:~252):
```cmake
if(EXISTS ${CMAKE_SOURCE_DIR}/config)
    list(APPEND _installer_stage_file_commands
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/config ${CMAKE_CURRENT_BINARY_DIR}/staging/config
    )
    list(APPEND _installer_stage_file_depends ${CMAKE_SOURCE_DIR}/config)
endif()
```

**Validation**:
1. Check if `${CMAKE_SOURCE_DIR}/config/` exists
2. If yes, verify staging includes it
3. If no, verify staging omits it (not an error)

**Expected Result**: If `config/` exists at repo root, it's staged. Otherwise, skipped.

---

### Phase 6: Payload Size Validation

**Expected Payload Size**:
- Executables: ~3 MB
- DLLs: ~30 MB
- Data files (JSON): ~5 MB
- TTS models: ~130 MB
- **Total uncompressed**: ~170 MB
- **Compressed (zip)**: ~180 MB (slight increase due to binary data)

**Validation**:
1. Check `out/build/x64-release/DiscoInstaller/payload.zip` size
2. Should be approximately 180 MB
3. If significantly smaller (e.g., 5 MB), DLLs or TTS models are missing

**Current payload.zip size** (from earlier tests): ~320 MB

**⚠️ DISCREPANCY**: This is too large. Possible causes:
- Includes debug symbols (`.pdb` files)
- Includes wxWidgets static libraries (if old staging code still present)
- Includes documentation files

**Action**: Verify staging does not include:
- `*.pdb` files
- `*.lib` files
- `docs/` folder

---

### Phase 7: Test Installation End-to-End

**Test Procedure**:
1. Build solution (full rebuild if needed)
2. Run `out/build/x64-release/bin/DiscoInstaller.exe` with admin rights
3. Install to `C:\Program Files\Disco Flight Assistant`
4. Check installed directory structure matches `docs/required-files.md` section 7
5. Launch `DiscoFlightAssistant.exe` from Start Menu shortcut
6. Verify app starts without errors
7. Check `C:\Program Files\Disco Flight Assistant\logs\disco.log` created
8. Verify DCS integration works (if DCS installed)

**Success Criteria**:
- ✅ All DLLs present in `bin/`
- ✅ `data/` tree complete with TTS models
- ✅ Application launches to main UI
- ✅ `logs/disco.log` created automatically
- ✅ No error dialogs about missing files

**Failure Modes**:
- ❌ "The code execution cannot proceed because sherpa-onnx-c-api.dll was not found" → DLL staging failed
- ❌ "Failed to initialize logging system" → `data/config/config.json` missing
- ❌ "Check the log in logs" but logs/ doesn't exist → This is expected; app creates it
- ❌ Shortcut points to wrong exe → InstallEngine.cpp line 299 not fixed

---

## Critical Files Checklist

Use this checklist to validate staging directory after build:

### Executables (staging/bin/)
- [ ] `DiscoFlightAssistant.exe` (~2 MB)
- [ ] `DiscoUninstaller.exe` (~2 MB)
- [ ] `DiscoExport.lua` (~10 KB)

### Runtime DLLs (staging/bin/)
- [ ] `sherpa-onnx-c-api.dll` (~1 MB)
- [ ] `sherpa-onnx-cxx-api.dll` (~15 MB)
- [ ] `onnxruntime.dll` (~8 MB)
- [ ] `onnxruntime_providers_shared.dll` (~1 MB)
- [ ] `cargs.dll` (~50 KB)
- [ ] `libespeak-ng.dll` (~2 MB)

### Data Files (staging/data/)
- [ ] `F4E_CommandTable.json`
- [ ] `checklists/` folder (3+ JSON files)
- [ ] `config/config.json`
- [ ] `controls/f4e_controls.json`
- [ ] `intents/` folder (3+ JSON files)
- [ ] `patterns/` folder (2+ JSON files)
- [ ] `sequences/` folder (2+ JSON files)
- [ ] `voices/en_US-joe-medium.onnx` (~63 MB)
- [ ] `voices/en_US-joe-medium.onnx.json`
- [ ] `voices/en_US-lessac-medium.onnx` (~63 MB)
- [ ] `voices/en_US-lessac-medium.onnx.json`

### Optional (staging/config/)
- [ ] `config.json` (if exists in source)

### Should NOT Be Present
- [ ] ❌ `*.pdb` files (debug symbols)
- [ ] ❌ `*.lib` files (link libraries)
- [ ] ❌ `docs/` folder (documentation)
- [ ] ❌ `lib/` folder (was incorrectly copied before)

---

## Implementation Steps (Immediate Actions)

### Step 1: Fix DLL Staging in CMakeLists.txt
**File**: `DiscoInstaller/CMakeLists.txt`  
**Location**: Around line 250

**Replace**:
```cmake
# Copy runtime DLLs from build output to staging/bin
file(GLOB RUNTIME_DLLS "${CMAKE_BINARY_DIR}/bin/*.dll")
foreach(dll IN LISTS RUNTIME_DLLS)
    get_filename_component(dll_name "${dll}" NAME)
    list(APPEND _installer_stage_file_commands
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${dll}" "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/${dll_name}"
    )
endforeach()
```

**With**:
```cmake
# Copy runtime DLLs from build output to staging/bin
# Explicit list to ensure build-time evaluation
list(APPEND _installer_stage_file_commands
    COMMAND ${CMAKE_COMMAND} -E copy_if_different 
        "${CMAKE_BINARY_DIR}/bin/cargs.dll" 
        "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/cargs.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different 
        "${CMAKE_BINARY_DIR}/bin/libespeak-ng.dll" 
        "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/libespeak-ng.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different 
        "${CMAKE_BINARY_DIR}/bin/onnxruntime.dll" 
        "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/onnxruntime.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different 
        "${CMAKE_BINARY_DIR}/bin/onnxruntime_providers_shared.dll" 
        "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/onnxruntime_providers_shared.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different 
        "${CMAKE_BINARY_DIR}/bin/sherpa-onnx-c-api.dll" 
        "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/sherpa-onnx-c-api.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different 
        "${CMAKE_BINARY_DIR}/bin/sherpa-onnx-cxx-api.dll" 
        "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/sherpa-onnx-cxx-api.dll"
)

# Add dependency on voice_engine to ensure DLLs are built first
list(APPEND _installer_stage_file_depends disco_voice_engine)
```

### Step 2: Clean Build & Verify Staging
```powershell
# Clean old build artifacts
Remove-Item "out/build/x64-release/DiscoInstaller/staging" -Recurse -Force -ErrorAction SilentlyContinue

# Rebuild
cmake --build out/build/x64-release --clean-first

# Verify staging
Get-ChildItem "out/build/x64-release/DiscoInstaller/staging/bin" -Filter "*.dll"
```

Expected output: 6 DLL files listed.

### Step 3: Verify Payload Zip
```powershell
# Check payload size
(Get-Item "out/build/x64-release/DiscoInstaller/payload.zip").Length / 1MB
```

Expected: ~180 MB (not 320 MB).

If still 320 MB, investigate staging directory for unwanted files:
```powershell
# List all files in staging with sizes
Get-ChildItem "out/build/x64-release/DiscoInstaller/staging" -Recurse -File | 
    Select-Object FullName, @{N="SizeMB";E={[math]::Round($_.Length/1MB, 2)}} |
    Sort-Object SizeMB -Descending
```

### Step 4: Test Installation
1. Run installer as admin
2. Install to test location (e.g., `C:\Disco_Test\`)
3. Launch application
4. Verify no DLL errors
5. Check logs/ created
6. Uninstall (test uninstaller too)

---

## Rollback Plan

If the explicit DLL list causes build failures:

1. Check if DLLs exist in `${CMAKE_BINARY_DIR}/bin/` after building DiscoFlightAssistant
2. If missing, check `voice_engine` post-build commands
3. Verify Sherpa-ONNX is downloaded (run `voice_engine/scripts/00_download_sherpa.ps1`)
4. If all else fails, temporarily add a custom target:

```cmake
add_custom_target(copy_runtime_dlls_for_installer
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_BINARY_DIR}/bin"
        "${CMAKE_CURRENT_BINARY_DIR}/staging/bin"
    DEPENDS DiscoFlightAssistant
    COMMENT "Copying runtime DLLs to staging"
)

add_dependencies(InstallerResources copy_runtime_dlls_for_installer)
```

---

## Success Metrics

### Build System
- ✅ `staging/bin/` contains 6 DLLs after build
- ✅ `staging/data/voices/` contains 2 `.onnx` files (~126 MB total)
- ✅ `payload.zip` size ~180 MB
- ✅ No `.pdb` or `.lib` files in staging

### Installation
- ✅ Installer completes without errors
- ✅ All files present in `C:\Program Files\Disco Flight Assistant\`
- ✅ DiscoFlightAssistant.exe launches to main UI
- ✅ logs/disco.log created automatically
- ✅ DCS integration script copied to Saved Games

### Runtime
- ✅ No "DLL not found" errors
- ✅ TTS voice synthesis works
- ✅ ASR (voice recognition) works
- ✅ DCS commands execute
- ✅ Checklists load and run

---

## Timeline

- **Step 1**: Fix CMakeLists.txt (5 minutes)
- **Step 2**: Clean build & verify (10 minutes)
- **Step 3**: Test installation (15 minutes)
- **Step 4**: Validate runtime (10 minutes)

**Total Estimated Time**: 40 minutes

---

**Document Revision**: 1.0  
**Last Updated**: 2026-03-08  
**Next Review**: After implementation of Step 1
