# Disco Flight Assistant - Custom C++ Installer

This directory contains the complete installer and uninstaller implementation for Disco Flight Assistant.

## Project Structure

```
DiscoInstaller/
├── CMakeLists.txt              # Main build configuration
├── installer/                  # Installer executable sources
│   ├── main_installer.cpp      # WinMain entry point
│   ├── InstallerApp.h/.cpp     # wxApp subclass
│   ├── installer.rc            # Windows resources
│   ├── InstallerApp.manifest   # UAC manifest
│   ├── engine/                 # Core installation logic
│   │   ├── InstallerConfig.h   # Shared data structures
│   │   ├── SystemProbe.*       # OS/disk/privilege checks
│   │   ├── RegistryManager.*   # Registry operations
│   │   ├── FileOperations.*    # File copy/delete with rollback
│   │   ├── ShortcutManager.*   # Shell shortcut creation
│   │   ├── FirewallManager.*   # Windows Firewall rules
│   │   ├── DependencyChecker.* # VCRedist detection
│   │   └── InstallEngine.*     # Orchestrator
│   ├── dcs/                    # DCS World integration
│   │   ├── DCSDetector.*       # Find DCS installations
│   │   ├── ExportLuaEditor.*   # Modify Export.lua safely
│   │   └── DCSIntegration.*    # Orchestrator
│   ├── gui/                    # wxWidgets wizard GUI
│   │   ├── InstallerWizard.*   # Wizard container
│   │   ├── InstallerTheme.*    # Visual constants
│   │   └── pages/              # Individual wizard pages
│   └── logging/                # Logging and rollback
│       ├── InstallLogger.*     # JSON log writer
│       └── RollbackManager.*   # Undo stack
├── uninstaller/                # Uninstaller executable sources
│   ├── main_uninstaller.cpp    # WinMain entry point
│   ├── UninstallerApp.h/.cpp   # wxApp subclass
│   ├── uninstaller.rc          # Windows resources
│   ├── UninstallerApp.manifest # UAC manifest
│   ├── engine/                 # Uninstall logic
│   │   ├── UninstallEngine.*   # Orchestrator
│   │   └── InstallLogReader.*  # Parse install_log.json
│   └── gui/                    # Uninstaller dialogs
│       ├── UninstallDialog.*   # Options dialog
│       └── UninstallProgressDlg.* # Progress dialog
└── tests/                      # Console test harness
    └── test_engine.cpp         # Tests engine without GUI

```

## Build Requirements

- **OS:** Windows 10/11 (x64 only)
- **Compiler:** MSVC 2019 or later
- **CMake:** 3.20 or later
- **wxWidgets:** 3.2 or later (adv, core, base components)
- **Windows SDK:** 10.0.17763.0 or later

## Building

### Prerequisites

1. Install wxWidgets (vcpkg recommended):
   ```
   vcpkg install wxwidgets:x64-windows
   ```

2. Set wxWidgets_ROOT_DIR if not using vcpkg:
   ```
   set wxWidgets_ROOT_DIR=C:\path\to\wxWidgets
   ```

### Standard Build

```bash
cmake -B build -S . -G Ninja -DCMAKE_TOOLCHAIN_FILE=[vcpkg root]/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
```

### With Test Harness

```bash
cmake -B build -S . -G Ninja -DDISCO_BUILD_INSTALLER_TESTS=ON
cmake --build build --config Release
build/InstallerTests.exe
```

## Output Artifacts

- `build/DiscoInstaller.exe` - Main installer (requires UAC elevation)
- `build/DiscoUninstaller.exe` - Uninstaller (requires UAC elevation)
- `build/InstallerTests.exe` - Console test harness (optional)

## Implementation Status

**Block 1: Project Scaffold** ✅ COMPLETE
- All stub files created
- CMake configuration complete
- Directory structure established
- Manifest and resource files created

**Next Steps:**
- Block 2: Implement SystemProbe (OS detection, DCS detection)
- Block 3: Implement RegistryManager
- Block 4: Implement FileOperations with rollback
- Block 5: Implement ExportLuaEditor (critical DCS integration)
- Block 6-12: GUI pages, system integration, logging, packaging

## Key Design Principles

1. **DISCO Naming:** All user-visible text uses "Disco Flight Assistant" (never "Jester")
2. **Unicode Throughout:** All strings are std::wstring / wchar_t, all Windows APIs use W-suffix
3. **Rollback on Failure:** Every destructive operation registers an undo action
4. **Thread Safety:** GUI updates from worker threads use wxCallAfter
5. **UAC Elevation:** Both executables require administrator privileges via manifest
6. **Self-Contained:** All shared engine code is statically linked into both executables

## Testing Strategy

See `docs/Docs 3-7-2026/07_TESTING_MATRIX.md` for complete test matrix covering:
- Fresh installation scenarios
- Upgrade scenarios
- Uninstall scenarios (complete, keep data, DCS-only)
- DCS integration edge cases
- Error handling and rollback
- Path edge cases (Unicode, spaces, long paths)

## Architecture Notes

### Two Executables Approach

- **DiscoInstaller.exe:** Copied to `<InstallPath>\bin\` during installation
- **DiscoUninstaller.exe:** Copied to `<InstallPath>\bin\` and registered in Windows uninstall registry

### Shared Code

Both executables share:
- `installer/engine/*` - Core engine components
- `installer/dcs/*` - DCS integration logic
- `installer/logging/*` - Logging and rollback

This ensures consistent behavior between installation and uninstallation.

### Export.lua Modification

The most critical operation. Uses sentinel comments to mark Disco's section:
```lua
-- [BEGIN] Disco Flight Assistant v1.0.0
local DiscoExportPath = [[C:\Path\To\Disco\bin\DiscoExport.lua]]
-- ... pcall wrapper ...
-- [END] Disco Flight Assistant
```

Always creates backup before modification; validates Lua syntax after.

## Contributing

When implementing new blocks:

1. Follow the architecture document: `docs/Docs 3-7-2026/01_ARCHITECTURE.md`
2. Use the prompts in: `docs/Docs 3-7-2026/08_AGENT_PROMPTS.md`
3. Test against scenarios in: `docs/Docs 3-7-2026/07_TESTING_MATRIX.md`
4. Maintain DISCO naming conventions throughout
5. All file paths must be Unicode-safe (no ANSI APIs)

## License

Same license as the main Disco Flight Assistant project.
