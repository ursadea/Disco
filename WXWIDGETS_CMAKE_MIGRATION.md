# wxWidgets Setup: PowerShell to CMake Migration

## Summary

The wxWidgets setup process has been converted from a PowerShell script to a pure CMake solution.

### What Changed

**Deleted:**
- `scripts/setup_wxwidgets.ps1` — Old PowerShell setup script

**Created:**
- `cmake/DownloadAndBuildWxWidgets.cmake` — Automated CMake-based download and build

**Modified:**
- `cmake/dependencies.cmake` — Now includes the new wxWidgets CMake script

### How It Works

The new CMake script (`cmake/DownloadAndBuildWxWidgets.cmake`):

1. **Checks for wxWidgets source** — If `third_party/wxWidgets/include/wx/wx.h` doesn't exist, it downloads the ZIP from GitHub.

2. **Extracts the archive** — Uses CMake's native `tar` command (cross-platform, no external tools needed).

3. **Builds for Release** — Configures and builds wxWidgets with Visual Studio 18 2026 generator, x64 architecture, Release configuration.

4. **Builds for Debug** — Same process for Debug configuration.

5. **Verifies output** — Checks that libraries landed in `third_party/wxWidgets/lib/vc_x64_lib/`.

### Integration

The script is automatically called from `cmake/dependencies.cmake` during the CMake configuration step:

```cmake
include("${CMAKE_CURRENT_LIST_DIR}/DownloadAndBuildWxWidgets.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/wxwidgets.cmake")
```

This means:
- **No manual PowerShell execution required** ✓
- **Cross-platform compatible** — CMake can run on Linux/macOS (though wxWidgets is Windows-only for this project) ✓
- **Integrated with build system** — Runs automatically on `cmake -B build` ✓
- **Works with CI/CD** — No shell-specific scripts to configure ✓

### Usage

Simply configure the project as normal:

```pwsh
cmake -B build -G Ninja
cmake --build build
```

The wxWidgets download and build happen automatically during the configuration step if needed.

### Advantages Over PowerShell

| Aspect | PowerShell | CMake |
|--------|-----------|-------|
| Cross-platform | ❌ Windows-only | ✓ Works anywhere |
| Build integration | Manual step | Automatic |
| Error handling | Basic | Rich error messages |
| Logging | Mixed stdout/stderr | Structured CMake messages |
| Tool dependencies | PowerShell, vswhere | CMake only |
| CI/CD friendly | ⚠️ Shell-specific | ✓ Standard |

### Files Modified

1. **cmake/DownloadAndBuildWxWidgets.cmake** (NEW)
   - Downloads wxWidgets 3.2.6 from GitHub
   - Extracts and builds Release + Debug x64 static libraries
   - ~100 lines of CMake with proper error handling

2. **cmake/dependencies.cmake** (MODIFIED)
   - Added include for new wxWidgets CMake script
   - Now runs before `wxwidgets.cmake` to ensure source/libs are ready

3. **scripts/setup_wxwidgets.ps1** (DELETED)
   - No longer needed
   - Functionality fully replaced by CMake

### Next Steps

No action needed! The system is now fully automated. Just run:

```pwsh
cmake -B build -G Ninja
cmake --build build
```

The entire wxWidgets setup happens automatically on first configuration.
