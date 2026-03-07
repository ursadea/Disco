# Phase 6 of 8 — System Integration, Logging, Rollback & Packaging
## Registry · Shortcuts · Firewall · InstallLogger · RollbackManager · Self-Extractor

---

## Part A: System Integration (Phase 5 in Requirements)

### A.1 System Integration Checklist

`InstallEngine::RunSystemIntegration()` must perform these steps in order:

```
Step 1:  Write HKLM\SOFTWARE\Disco Flight Assistant registry keys
Step 2:  Write Windows Uninstall registry entry (makes app appear in Settings → Apps)
Step 3:  Create Start Menu folder and shortcuts
Step 4:  Create Desktop shortcut (if user selected)
Step 5:  Add Windows Firewall rules
Step 6:  Register uninstaller path in uninstall key
```

### A.2 Registry — Complete Value List

**Key:** `HKLM\SOFTWARE\Disco Flight Assistant`

```cpp
// Write these after successful file installation
RegistryManager::WriteString(HKLM, L"SOFTWARE\\Disco Flight Assistant",
    L"InstallPath",    config.installPath);
RegistryManager::WriteString(HKLM, L"SOFTWARE\\Disco Flight Assistant",
    L"Version",        L"1.0.0");
RegistryManager::WriteString(HKLM, L"SOFTWARE\\Disco Flight Assistant",
    L"InstallDate",    GetTodayAsYYYYMMDD());  // e.g. L"20250307"
RegistryManager::WriteString(HKLM, L"SOFTWARE\\Disco Flight Assistant",
    L"Publisher",      L"Your Name / Organization");

// Write DCS paths as multi-string (REG_MULTI_SZ)
// Each selected DCS saved games path on its own line
// Use RegSetValueExW with REG_MULTI_SZ type directly (RegistryManager needs a WriteMultiSz method)
```

**Key:** `HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\DiscoFlightAssistant`

```cpp
std::wstring uninstallKey =
    L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\DiscoFlightAssistant";
std::wstring uninstallerPath =
    L"\"" + config.installPath + L"\\bin\\DiscoUninstaller.exe\"";

RegistryManager::WriteString(HKLM, uninstallKey, L"DisplayName",
    L"Disco Flight Assistant");
RegistryManager::WriteString(HKLM, uninstallKey, L"DisplayVersion",
    L"1.0.0");
RegistryManager::WriteString(HKLM, uninstallKey, L"Publisher",
    L"Your Name / Organization");
RegistryManager::WriteString(HKLM, uninstallKey, L"InstallLocation",
    config.installPath);
RegistryManager::WriteString(HKLM, uninstallKey, L"UninstallString",
    uninstallerPath);
RegistryManager::WriteString(HKLM, uninstallKey, L"DisplayIcon",
    config.installPath + L"\\bin\\DiscoFlightAssistant.exe,0");
RegistryManager::WriteDword(HKLM, uninstallKey, L"EstimatedSize",
    (DWORD)(config.requiredDiskBytes / 1024));  // Value is in KB
RegistryManager::WriteString(HKLM, uninstallKey, L"InstallDate",
    GetTodayAsYYYYMMDD());
RegistryManager::WriteString(HKLM, uninstallKey, L"HelpLink",
    L"https://your-docs-url.example.com");
RegistryManager::WriteDword(HKLM, uninstallKey, L"NoModify",  1);
RegistryManager::WriteDword(HKLM, uninstallKey, L"NoRepair",  1);
// WindowsInstaller = 0 means this is NOT an MSI install
RegistryManager::WriteDword(HKLM, uninstallKey, L"WindowsInstaller", 0);
```

### A.3 Shortcut Paths

```cpp
// Get known folder paths
auto GetKnownFolder = [](REFKNOWNFOLDERID id) -> std::wstring {
    PWSTR path = nullptr;
    SHGetKnownFolderPath(id, 0, nullptr, &path);
    std::wstring result(path);
    CoTaskMemFree(path);
    return result;
};

std::wstring desktopDir     = GetKnownFolder(FOLDERID_Desktop);        // Per-user
std::wstring startMenuDir   = GetKnownFolder(FOLDERID_CommonPrograms);  // All users
std::wstring appMenuFolder  = startMenuDir + L"\\Disco Flight Assistant";

// Create the Start Menu subfolder
CreateDirectoryW(appMenuFolder.c_str(), nullptr);

std::wstring exePath         = config.installPath + L"\\bin\\DiscoFlightAssistant.exe";
std::wstring uninstallerPath = config.installPath + L"\\bin\\DiscoUninstaller.exe";

// Start Menu — Application
ShortcutManager::CreateShortcut(
    appMenuFolder + L"\\Disco Flight Assistant.lnk",
    exePath, L"", config.installPath + L"\\bin",
    L"Disco Flight Assistant - AI Flight Copilot for DCS World",
    exePath, 0);

// Start Menu — Uninstaller
ShortcutManager::CreateShortcut(
    appMenuFolder + L"\\Uninstall Disco Flight Assistant.lnk",
    uninstallerPath, L"", config.installPath + L"\\bin",
    L"Uninstall Disco Flight Assistant",
    uninstallerPath, 0);

// Desktop (conditional)
if (config.shortcuts.desktopShortcut) {
    ShortcutManager::CreateShortcut(
        desktopDir + L"\\Disco Flight Assistant.lnk",
        exePath, L"", config.installPath + L"\\bin",
        L"Disco Flight Assistant",
        exePath, 0);
}
```

### A.4 Firewall Rules

```cpp
// Called after file installation, before completion
// The exe must exist before rules are added (some security software validates the path)
FirewallManager::AddApplicationRule(
    config.installPath + L"\\bin\\DiscoFlightAssistant.exe",
    L"Disco Flight Assistant",
    L"Disco Flight Assistant - DCS World Voice Assistant"
);
```

---

## Part B: Logging System

### B.1 InstallLogger

**File:** `installer/logging/InstallLogger.h/.cpp`

```cpp
class InstallLogger {
public:
    explicit InstallLogger(const std::wstring& logFilePath);
    ~InstallLogger();  // Flushes and closes on destruction

    void Log(const std::wstring& msg);
    void LogError(const std::wstring& msg);
    void LogException(const char* what);

    // Called by FileOperations for every file copied
    void LogInstalledFile(const std::wstring& filePath);

    // Called by DCSIntegration
    void LogDCSIntegration(const std::wstring& savedGamesPath,
                           const std::wstring& exportLuaPath,
                           const std::wstring& backupPath);

    // Called by RegistryManager wrappers
    void LogRegistryKey(HKEY root, const std::wstring& subKey);

    // Called by ShortcutManager
    void LogShortcut(const std::wstring& lnkPath);

    // Serializes everything to JSON
    void WriteLogFile();

    // For uninstaller: provides the deserialized file/key/path lists
    struct InstallRecord {
        std::wstring              installDir;
        std::wstring              version;
        std::wstring              installDate;
        std::vector<std::wstring> installedFiles;
        std::vector<std::wstring> exportLuaPaths;
        std::vector<std::wstring> shortcutPaths;
        std::vector<std::wstring> registryKeys;
        std::wstring              firewallRuleName;
    };

    static InstallRecord ReadLogFile(const std::wstring& logFilePath);

private:
    std::wstring              m_logFilePath;
    std::vector<std::wstring> m_installedFiles;
    std::vector<std::wstring> m_exportLuaPaths;
    std::vector<std::wstring> m_shortcutPaths;
    std::vector<std::wstring> m_registryKeys;
    std::vector<std::wstring> m_logLines;        // Human-readable log entries
    std::wstring              m_firewallRule;
    std::mutex                m_mutex;           // Worker thread writes to logger
};
```

### B.2 install_log.json Format

```json
{
  "version": "1.0.0",
  "installDate": "20250307",
  "installDir": "C:\\Program Files\\Disco Flight Assistant",
  "firewallRule": "Disco Flight Assistant",
  "installedFiles": [
    "C:\\Program Files\\Disco Flight Assistant\\bin\\DiscoFlightAssistant.exe",
    "C:\\Program Files\\Disco Flight Assistant\\bin\\DiscoUninstaller.exe",
    "C:\\Program Files\\Disco Flight Assistant\\lib\\wxbase330u_vc_custom.dll"
  ],
  "exportLuaPaths": [
    "C:\\Users\\Pilot\\Saved Games\\DCS\\Scripts\\Export.lua",
    "C:\\Users\\Pilot\\Saved Games\\DCS.openbeta\\Scripts\\Export.lua"
  ],
  "shortcutPaths": [
    "C:\\Users\\Public\\Desktop\\Disco Flight Assistant.lnk",
    "C:\\ProgramData\\Microsoft\\Windows\\Start Menu\\Programs\\Disco Flight Assistant\\Disco Flight Assistant.lnk"
  ],
  "registryKeys": [
    "HKLM\\SOFTWARE\\Disco Flight Assistant",
    "HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\DiscoFlightAssistant"
  ],
  "logEntries": [
    "[2025-03-07 14:32:01] Installation started",
    "[2025-03-07 14:32:05] Files installed successfully",
    "[2025-03-07 14:32:06] DCS integration complete"
  ]
}
```

Use a minimal JSON writer — no external library needed for this simple structure. The AI agent can generate a lightweight `JsonWriter` class.

---

## Part C: Rollback Manager

### C.1 RollbackManager

**File:** `installer/logging/RollbackManager.h/.cpp`

```cpp
class RollbackManager {
public:
    using RollbackAction = std::function<void()>;

    // Push an undo action. Actions are called in LIFO order on rollback.
    void Push(RollbackAction action);

    // Execute all undo actions in reverse order
    // Called by InstallEngine when a step returns false
    void Rollback(InstallLogger& logger);

    // Clear without executing (called on successful install)
    void Clear();

    bool HasActions() const;

private:
    std::vector<RollbackAction> m_actions;
    std::mutex                  m_mutex;
};
```

### C.2 Rollback Integration Pattern

Every destructive operation in `FileOperations` and `DCSIntegration` pushes a matching undo:

```cpp
// FileOperations::CopyFile()
bool FileOperations::CopyFile(const std::wstring& src, const std::wstring& dst) {
    if (!CopyFileW(src.c_str(), dst.c_str(), FALSE)) {
        m_logger.LogError(L"CopyFile failed: " + dst);
        return false;
    }
    m_logger.LogInstalledFile(dst);
    // Register rollback: delete the copied file
    m_rollback.Push([dst]() {
        DeleteFileW(dst.c_str());
    });
    return true;
}

// FileOperations::CreateDir()
bool FileOperations::CreateDir(const std::wstring& path) {
    if (CreateDirectoryW(path.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS) {
        m_rollback.Push([path]() {
            RemoveDirectoryW(path.c_str());  // Only removes if empty
        });
        return true;
    }
    return false;
}
```

### C.3 Rollback Trigger in InstallEngine

```cpp
// Called from ProgressPage when worker thread returns false
void InstallEngine::TriggerRollback() {
    m_progressCb(0, L"Rolling back installation...");
    m_logger.Log(L"Rollback initiated");
    m_rollback.Rollback(m_logger);
    m_logger.Log(L"Rollback complete");
    m_logger.WriteLogFile();  // Write log even on failure
}
```

---

## Part D: Packaging — Self-Extracting Executable

### D.1 Strategy

The final deliverable is a single `DiscoSetup.exe` that contains:
- `DiscoFlightAssistant.exe` (the main app)
- `DiscoUninstaller.exe`
- All DLLs from `lib/`
- All data files
- All documentation
- `vc_redist.x64.exe` (bundled VCRedist)

The installer **self-extracts** these to a temp directory, then runs the installation logic from memory / temp paths, copying to the final destination.

### D.2 Resource Embedding Approach

Use Windows resource sections to embed a compressed archive:

```
1. Build step: Pack all payload files into a .zip using zlib or minizip
2. Add the .zip as a custom resource in installer.rc:
      IDR_PAYLOAD  PAYLOAD  "payload.zip"
3. At runtime, extract via FindResource / LoadResource / LockResource
4. Decompress to %TEMP%\DiscoInstaller_<random>\
5. Use these temp paths as the source for all copy operations
6. Clean up temp directory on install success or rollback
```

**installer.rc entry:**
```rc
#include "resource.h"
IDR_PAYLOAD    PAYLOAD    "payload.zip"
IDI_ICON       ICON       "resources\\installer_icon.ico"

VS_VERSION_INFO VERSIONINFO
FILEVERSION     1,0,0,0
PRODUCTVERSION  1,0,0,0
BEGIN
  BLOCK "StringFileInfo"
  BEGIN
    BLOCK "040904E4"
    BEGIN
      VALUE "CompanyName",      "Your Name"
      VALUE "FileDescription",  "Disco Flight Assistant Installer"
      VALUE "FileVersion",      "1.0.0.0"
      VALUE "InternalName",     "DiscoSetup"
      VALUE "ProductName",      "Disco Flight Assistant"
      VALUE "ProductVersion",   "1.0.0"
    END
  END
  BLOCK "VarFileInfo"
  BEGIN
    VALUE "Translation", 0x0409, 1252
  END
END
```

### D.3 Extraction Code

```cpp
class PayloadExtractor {
public:
    // Extracts embedded PAYLOAD resource to a temp directory
    // Returns the temp directory path, or empty string on failure
    static std::wstring Extract();

    // Cleans up the temp directory
    static void Cleanup(const std::wstring& tempDir);

private:
    static std::wstring CreateTempDir();
    // Uses miniz or zlib to decompress the zip
    static bool DecompressZip(const void* zipData, size_t zipSize,
                               const std::wstring& destDir);
};
```

### D.4 Build Pipeline Steps

Document these steps for the build system (CMake or a build script):

```
Step 1: Build DiscoFlightAssistant.exe (main app — existing build)
Step 2: Build DiscoUninstaller.exe
Step 3: Collect all payload files into staging/
        staging/
        ├── bin/DiscoFlightAssistant.exe
        ├── bin/DiscoUninstaller.exe
        ├── lib/*.dll
        ├── data/**
        ├── config/disco_default.cfg
        ├── docs/**
        └── redist/vc_redist.x64.exe

Step 4: Compress staging/ → payload.zip (using cmake -E tar or a Python script)
Step 5: Build DiscoInstaller.exe (embeds payload.zip via .rc file)
Step 6: Sign DiscoSetup.exe with signtool.exe (requires code signing certificate)
        signtool sign /tr http://timestamp.digicert.com /td sha256 /fd sha256
                      /a DiscoSetup.exe
```

### D.5 Silent Install Mode

Support command-line parameters for enterprise/automated deployment:

```
DiscoSetup.exe /S                           Silent install, all defaults
DiscoSetup.exe /S /D=C:\Custom\Path         Silent install to custom directory
DiscoSetup.exe /S /NODCS                    Silent install, skip DCS integration
DiscoSetup.exe /S /LOG=C:\install.log       Silent install with external log path
```

Parse these in `InstallerApp::OnInit()` using `wxCmdLineParser` or manual `GetCommandLineW()` parsing. If `/S` is detected, skip showing the wizard and run the engine directly with default/specified config.

---

## Part E: Code Signing Note

The installer **must** be code-signed or Windows SmartScreen will block it for every user. Options:

1. **Extended Validation (EV) Certificate** — immediate SmartScreen trust; ~$300/year from DigiCert, Sectigo, etc.
2. **Standard OV Certificate** — requires reputation building (many downloads before SmartScreen stops blocking); ~$100–200/year
3. **Self-signed** (development only) — users must manually bypass SmartScreen; not acceptable for distribution

The build pipeline's signing step uses:
```
signtool.exe sign
    /tr http://timestamp.digicert.com   (RFC 3161 timestamp server)
    /td sha256
    /fd sha256
    /a                                   (automatically selects best cert from store)
    DiscoSetup.exe
```
