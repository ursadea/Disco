# Disco Flight Assistant — Custom C++ Installer Implementation Plan
## Master Index

**Project:** Disco Flight Assistant Windows Installer  
**Technology:** C++ with wxWidgets GUI  
**Target OS:** Windows 10 / Windows 11 (x64)  
**AI Agents:** Claude Sonnet 4.5 + GitHub Copilot  

---

## Document Map

| File | Contents | Est. Complexity |
|------|----------|-----------------|
| `01_ARCHITECTURE.md` | Project structure, build system, class hierarchy | Medium |
| `02_PHASE1_CORE_ENGINE.md` | InstallerEngine, SystemProbe, RegistryManager, FileOps | High |
| `03_PHASE2_DCS_INTEGRATION.md` | DCS detection, export.lua read/write/validate | High |
| `04_PHASE3_GUI_WIZARD.md` | wxWidgets wizard pages, layout, event wiring | High |
| `05_PHASE4_UNINSTALLER.md` | Uninstaller exe, GUI, file/registry/DCS cleanup | High |
| `06_PHASE5_SYSTEM_INTEGRATION.md` | Registry uninstall entry, shortcuts, firewall, UAC | Medium |
| `07_PHASE6_LOGGING_ROLLBACK.md` | InstallLog, rollback engine, error recovery | Medium |
| `08_PHASE7_PACKAGING.md` | Self-extractor, embedded resources, build pipeline | Medium |
| `09_TESTING_MATRIX.md` | Test cases per scenario from requirements | Low |
| `10_AGENT_PROMPTS.md` | Ready-to-use prompts for Claude / Copilot per phase | Low |

---

## Implementation Order

```
Phase 1 → Core Engine & System Probe     (no GUI, testable independently)
Phase 2 → DCS Integration Engine         (no GUI, testable independently)
Phase 3 → wxWidgets GUI Wizard           (wires to Phase 1 & 2)
Phase 4 → Uninstaller                    (separate executable)
Phase 5 → System Integration             (registry, shortcuts, firewall)
Phase 6 → Logging & Rollback             (cross-cutting, add throughout)
Phase 7 → Packaging                      (final build artifact)
```

---

## Key Design Decisions

- **Two executables:** `DiscoInstaller.exe` and `DiscoUninstaller.exe`  
  - Uninstaller is copied to the installation directory at install time  
  - Uninstaller path is written to the Windows Uninstall registry key  
- **Single UAC elevation:** Installer manifest requires admin; uninstaller does too  
- **Install log:** JSON file written to `<InstallDir>\install_log.json`; uninstaller reads it  
- **Rollback:** Every destructive operation pushes a rollback action; on failure, pop and undo  
- **wxWidgets version:** Match whatever version the main Disco app already uses  
- **Unicode throughout:** All paths and strings use `wxString` / `std::wstring`  

---

## Prerequisites for AI Agents

Before beginning any phase, agents should confirm:

1. wxWidgets headers and libs are accessible (`wx/wx.h` resolves)
2. Target is Windows x64, MSVC or MinGW-w64
3. The main Disco app build directory is known (for embedding binaries)
4. A `resources/` folder exists for icons, branding images
5. `winreg.h`, `shlobj.h`, `shellapi.h` Windows SDK headers are available
