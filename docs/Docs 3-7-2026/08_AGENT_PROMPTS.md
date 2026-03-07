# Phase 8 of 8 — AI Agent Prompts
## Ready-to-use prompts for Claude Sonnet 4.5 and GitHub Copilot

**Usage:** Copy each prompt block and paste it directly to the agent. Each prompt is self-contained and assumes the agent has access to the relevant plan document.

---

## How to Use These Prompts

- **Claude Sonnet 4.5 (claude.ai or API):** Paste the full prompt. Attach the relevant plan `.md` file when the prompt says "refer to the plan."
- **GitHub Copilot (VS Code / Visual Studio):** Use the shorter, more targeted prompts in Copilot Chat (`Ctrl+Shift+I`). Open the relevant `.h` or `.cpp` file first so Copilot has context.
- **Iteration tip:** After each agent output, review it against the plan, then use the correction prompts at the bottom of this document.

---

## BLOCK 1 — Project Scaffold

**Use with:** Claude Sonnet 4.5  
**Reference doc:** `01_ARCHITECTURE.md`

```
You are implementing a Windows C++ installer for "Disco Flight Assistant."

Using the architecture document I have attached, scaffold the complete project directory structure. Create all .h and .cpp files with correct include guards, namespace declarations, and stub implementations (empty method bodies that return false or a default value).

Requirements:
- Two executables: DiscoInstaller.exe and DiscoUninstaller.exe
- wxWidgets GUI (assume wxWidgets is available; use wx/wx.h)
- Windows SDK headers: windows.h, shlobj.h, shellapi.h, winreg.h, netfw.h
- All strings are Unicode (wchar_t / std::wstring)
- MSVC or MinGW-w64 compatible

Output: One file at a time, starting with CMakeLists.txt, then the .h files in engine/, then the .cpp stubs. After each file, wait for me to confirm before continuing.
```

---

## BLOCK 2 — SystemProbe Implementation

**Use with:** Claude Sonnet 4.5  
**Reference doc:** `02_PHASE1_CORE_ENGINE.md`, section 1

```
Implement the SystemProbe class for a Windows C++ installer.

File: installer/engine/SystemProbe.cpp

Requirements (from the plan):
1. CheckWindowsVersion: Use RtlGetVersion from ntdll.dll. Require Windows 10 or later. Store human-readable version string in config.detectedOSVersion.
2. CheckAdminPrivileges: Use CheckTokenMembership against BUILTIN\Administrators SID.
3. CheckArchitecture: Use IsWow64Process2 or SYSTEM_INFO to detect x64.
4. CheckDiskSpace: Use GetDiskFreeSpaceExW. Extract drive letter from the installPath.
5. DetectExistingInstallation: Read from HKLM\SOFTWARE\Disco Flight Assistant\InstallPath and Version using RegOpenKeyExW and RegQueryValueExW.
6. DetectDCSInstallations: Check registry keys for Eagle Dynamics, then filesystem fallback paths. Use SHGetKnownFolderPath(FOLDERID_SavedGames) for Saved Games root. Fill config.dcsInstances vector.

The InstallerConfig struct is defined as shown in 01_ARCHITECTURE.md.

Use only Windows SDK and C++ standard library. No third-party libraries.
Provide the full .cpp implementation, not just snippets.
```

---

## BLOCK 3 — RegistryManager Implementation

**Use with:** GitHub Copilot (open `RegistryManager.cpp` first)

```
// Implement all methods of RegistryManager.
// Use RegOpenKeyExW, RegQueryValueExW, RegSetValueExW, RegDeleteKeyExW.
// All operations target 64-bit registry view (KEY_WOW64_64KEY flag).
// Return false on any Windows API failure; do not throw exceptions.
// Log failures with OutputDebugStringW for debugging.
```

---

## BLOCK 4 — FileOperations Implementation

**Use with:** Claude Sonnet 4.5  
**Reference doc:** `02_PHASE1_CORE_ENGINE.md`, section 3

```
Implement the FileOperations class for the Disco Flight Assistant installer.

File: installer/engine/FileOperations.cpp

Each method must:
1. Perform the file operation using Windows API (CopyFileW, CreateDirectoryW, DeleteFileW, etc.)
2. Register a compensating rollback action with m_rollback.Push(lambda)
3. Log the action with m_logger.LogInstalledFile() or m_logger.Log()
4. Return false on failure without throwing

Special requirements:
- BackupFile: append timestamp suffix like ".bak.20250307_143201"
- DeleteFile: if GetLastError() returns ERROR_SHARING_VIOLATION, use MoveFileExW with MOVEFILE_DELAY_UNTIL_REBOOT
- CopyDirTree: recursive; preserve directory structure; call CopyFile for each file found

The RollbackManager and InstallLogger interfaces are already stubbed in their .h files.
Provide the full .cpp implementation.
```

---

## BLOCK 5 — ExportLuaEditor Implementation

**Use with:** Claude Sonnet 4.5  
**Reference doc:** `03_PHASE2_DCS_INTEGRATION.md`, section 3

```
Implement the ExportLuaEditor class for the Disco Flight Assistant installer.

File: installer/dcs/ExportLuaEditor.cpp

This is the most critical file. It safely modifies DCS World's Export.lua.

Exact Disco entry format to write (copy this exactly — do not paraphrase):
  -- [BEGIN] Disco Flight Assistant v{VERSION} (installed {DATE})
  local DiscoExportPath = [[{INSTALL_PATH}\bin\DiscoExport.lua]]
  if lfs.attributes(DiscoExportPath, "mode") == "file" then
      local ok, err = pcall(dofile, DiscoExportPath)
      if not ok then
          log.write("Disco", log.ERROR, "Failed to load export: " .. tostring(err))
      end
  else
      log.write("Disco", log.WARNING, "Export script not found: " .. DiscoExportPath)
  end
  -- [END] Disco Flight Assistant

Implement all methods:
- Analyze(): returns FileState enum value
- BackupFile(): copies file with timestamp suffix, returns backup path
- Install(): handles all three FileState cases
- Remove(): removes Disco section, preserves all other content, cleans up extra blank lines
- ValidateLuaSyntax(): heuristic checks as described in the plan
- FindDiscoSection(): finds BEGIN and END sentinel positions in content string

Use std::wifstream/wofstream for file I/O. Handle UTF-8 BOM if present.
Provide the full .cpp implementation.
```

---

## BLOCK 6 — wxWizard GUI Pages

**Use with:** Claude Sonnet 4.5  
**Reference doc:** `04_PHASE3_GUI_WIZARD.md`

```
Implement the InstallerWizard and all wizard pages for the Disco Flight Assistant installer using wxWidgets.

File set: installer/gui/InstallerWizard.cpp and installer/gui/pages/*.cpp

Requirements:
- Use wxWizard as the container (from wx/wizard.h, requires wxadv library)
- 8 pages: Welcome, License, InstallDir, DCSConfig, Components, Summary, Progress, Completion
- All pages derive from wxWizardPageSimple
- Page chain set with wxWizardPageSimple::Chain()
- Cancel confirmation dialog on wxEVT_WIZARD_CANCEL
- Page validation on wxEVT_WIZARD_PAGE_CHANGING (veto if invalid)

Start with these files in order:
1. InstallerTheme.h/.cpp — colors, fonts, helper functions
2. InstallerWizard.h/.cpp — container only; page instantiation; event binding
3. WelcomePage.h/.cpp — with upgrade notice box (conditional)
4. InstallDirPage.h/.cpp — with Browse button and real-time validation
5. ProgressPage.h/.cpp — gauge + log textctrl + worker thread via std::thread; use CallAfter for UI updates

Implement one file at a time and wait for confirmation. Do not use deprecated wxWidgets APIs.
```

---

## BLOCK 7 — InstallDirPage Validation (Copilot)

**Use with:** GitHub Copilot (open `InstallDirPage.cpp`)

```
// Implement ValidatePath() for the install directory page.
// It must:
// 1. Extract the drive letter from path and call GetDiskFreeSpaceExW
// 2. Compare available bytes against config.requiredDiskBytes
// 3. Try to create a temp file to verify write permission (then delete it)
// 4. Check if path is a subdirectory of any DCS instance path (warn, don't block)
// 5. Enable/disable the wizard's Next button based on validity
// 6. Update m_spaceAvailLabel with human-readable free space (GB/MB)
// Return true if path is valid and user may proceed.
```

---

## BLOCK 8 — Uninstaller Dialog

**Use with:** Claude Sonnet 4.5  
**Reference doc:** `05_PHASE4_UNINSTALLER.md`

```
Implement the UninstallDialog and UninstallProgressDlg for the Disco Flight Assistant uninstaller.

Files: uninstaller/gui/UninstallDialog.cpp, UninstallProgressDlg.cpp

UninstallDialog requirements:
- wxDialog (not wxWizard — this is a single dialog, not a wizard)
- Shows installed version and location (read from install_log.json via InstallLogReader)
- Three radio buttons: Complete / Keep Settings / DCS Only
- Uninstall button triggers confirmation MessageBox (wxYES_NO, wxNO_DEFAULT)
- Cancel button closes dialog with no action
- On confirm: disables buttons, creates UninstallProgressDlg, calls StartUninstall()

UninstallProgressDlg requirements:
- wxDialog with wxGauge, wxStaticText, read-only wxTextCtrl, Cancel button
- StartUninstall() launches std::thread; worker calls UninstallEngine methods in order
- Worker thread communicates to GUI only via CallAfter()
- On completion: shows success/failure message, enables Close button
- Self-deletion scheduled via batch file trick at the end of Complete uninstall

Provide complete implementations for both files.
```

---

## BLOCK 9 — InstallLogger & JSON Writer

**Use with:** Claude Sonnet 4.5  
**Reference doc:** `06_PHASE5_SYSTEM_INTEGRATION_LOGGING_PACKAGING.md`, Part B

```
Implement InstallLogger and a minimal JSON writer for the Disco Flight Assistant installer.

Files: installer/logging/InstallLogger.cpp

Requirements:
- Thread-safe: m_logLines, m_installedFiles, etc. are protected by std::mutex
- WriteLogFile() serializes to JSON format exactly as shown in the plan
- Do NOT use any JSON library — implement a minimal JsonWriter helper class
  that can write: string values, string arrays, and nested objects
- ReadLogFile() is a static method that parses the JSON and returns an InstallRecord
  Implement a minimal JSON parser sufficient for this specific file format (no need for
  a full-featured parser — the format is fixed and machine-generated)
- LogInstalledFile() appends to m_installedFiles AND to m_logLines with timestamp
- All timestamps in ISO 8601 format: YYYY-MM-DD HH:MM:SS

The JSON structure to read/write is shown in the plan document.
```

---

## BLOCK 10 — RollbackManager

**Use with:** GitHub Copilot (open `RollbackManager.cpp`)

```
// Implement RollbackManager.
// Push() appends a std::function<void()> to m_actions vector (thread-safe with mutex).
// Rollback() iterates m_actions in REVERSE order, calls each action, logs success/failure.
// If an action throws, catch the exception, log it, and continue with the next action.
// Clear() empties the vector without executing actions.
// This must be callable from both the main thread and worker threads.
```

---

## BLOCK 11 — System Integration (Registry + Shortcuts + Firewall)

**Use with:** Claude Sonnet 4.5  
**Reference doc:** `06_PHASE5_SYSTEM_INTEGRATION_LOGGING_PACKAGING.md`, Part A

```
Implement three classes for the Disco Flight Assistant installer's system integration phase:

1. ShortcutManager (installer/engine/ShortcutManager.cpp)
   - Use IShellLink COM interface and IPersistFile
   - CreateShortcut(): takes linkPath, targetPath, arguments, workingDir, description, iconPath, iconIndex
   - Initialize COM (assume already initialized by app)
   - Return false on any HRESULT failure

2. FirewallManager (installer/engine/FirewallManager.cpp)
   - Use INetFwPolicy2 and INetFwRules COM interfaces
   - AddApplicationRule(): creates both inbound and outbound ALLOW rules for the exe
   - RemoveRule(): removes rule by name
   - RuleExists(): returns bool

3. InstallEngine::RunSystemIntegration() method (add to existing InstallEngine.cpp)
   - Writes all registry values listed in the plan (complete list, not a summary)
   - Creates Start Menu folder and both shortcuts
   - Creates Desktop shortcut if config.shortcuts.desktopShortcut is true
   - Calls FirewallManager::AddApplicationRule
   - Each step registers a rollback action
   - Each step logs what was done

Provide complete implementations.
```

---

## BLOCK 12 — PayloadExtractor & Silent Mode

**Use with:** Claude Sonnet 4.5  
**Reference doc:** `06_PHASE5_SYSTEM_INTEGRATION_LOGGING_PACKAGING.md`, Part D

```
Implement the PayloadExtractor class and silent install argument parsing for the Disco Flight Assistant installer.

1. PayloadExtractor (installer/engine/PayloadExtractor.cpp)
   - Use FindResourceW / LoadResource / LockResource to access IDR_PAYLOAD resource
   - Use miniz (single-header, public domain) to decompress the zip
   - Extract to %TEMP%\DiscoInstaller_{GetTickCount64()}\
   - Store extracted root path for use by FileOperations
   - Cleanup(): remove the temp directory recursively

2. Silent mode in InstallerApp::OnInit()
   - Parse GetCommandLineW() for /S, /D=path, /NODCS, /LOG=path flags
   - If /S detected: skip wizard, build InstallerConfig from flags + defaults, run engine directly
   - Engine progress goes to log file only (no GUI updates needed in silent mode)
   - Exit process with 0 on success, 1 on failure (for scripted deployment)

Include the miniz.h single-header library inclusion approach (user will add miniz.h to project).
```

---

## Correction / Iteration Prompts

Use these when agent output has specific issues:

**If the agent forgot thread safety:**
```
The UI updates in ProgressPage are missing thread safety. In wxWidgets, you must NEVER
call any wx control method from a non-GUI thread. Replace all direct control updates in
the worker thread lambda with CallAfter([this, ...]{ ... }). Rewrite StartInstallation()
with this fix.
```

**If the agent used deprecated wxWizard APIs:**
```
wxWizard::RunWizard() is the correct entry point. Do not use wxWizard::ShowPage() directly.
Use wxWizardPageSimple::Chain(page1, page2) for navigation, not SetNext/SetPrev on each page.
Fix the page chain setup in InstallerWizard's constructor.
```

**If the agent hardcoded paths instead of using config:**
```
Replace all hardcoded paths with values from the InstallerConfig struct (m_config member).
The only path that may be hardcoded is the default install path shown to the user before
they confirm it: L"C:\\Program Files\\Disco Flight Assistant". All other paths must come
from config.
```

**If the agent used `std::string` instead of `std::wstring`:**
```
This installer targets Windows with Unicode. Replace all std::string and narrow-character
APIs with std::wstring and wide-character Windows APIs (e.g., CreateFileW not CreateFileA,
RegOpenKeyExW not RegOpenKeyExA). The project is compiled with /DUNICODE /D_UNICODE.
```

**If Export.lua modification doesn't use the exact sentinel format:**
```
The sentinel comments must be exactly:
  -- [BEGIN] Disco Flight Assistant
  -- [END] Disco Flight Assistant
These are used to find and replace the section in upgrades and to remove it in uninstall.
Any variation will break the detection logic. Fix ExportLuaEditor to use these exact strings.
```
