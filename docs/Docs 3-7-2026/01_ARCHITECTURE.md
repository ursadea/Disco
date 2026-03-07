# Phase 1 of 8 — Architecture & Project Structure
## Disco Flight Assistant Custom C++ Installer

---

## 1. Repository Layout

Create the following directory structure alongside the main Disco project:

```
DiscoInstaller/
├── CMakeLists.txt                  # or installer.vcxproj
├── installer/
│   ├── main_installer.cpp          # WinMain entry point, installer app
│   ├── InstallerApp.h/.cpp         # wxApp subclass for installer
│   ├── InstallerApp.manifest       # UAC requireAdministrator
│   ├── installer.rc                # Windows resource file (icon, version info)
│   │
│   ├── engine/
│   │   ├── SystemProbe.h/.cpp      # OS/disk/arch/privilege checks
│   │   ├── RegistryManager.h/.cpp  # All registry read/write operations
│   │   ├── FileOperations.h/.cpp   # Copy, delete, mkdir with rollback hooks
│   │   ├── ShortcutManager.h/.cpp  # Shell shortcut creation/removal
│   │   ├── FirewallManager.h/.cpp  # Windows Firewall rule add/remove
│   │   ├── DependencyChecker.h/.cpp# VCRedist, .NET detection/install
│   │   └── InstallEngine.h/.cpp    # Orchestrates all engine components
│   │
│   ├── dcs/
│   │   ├── DCSDetector.h/.cpp      # Finds DCS installs + Saved Games paths
│   │   ├── ExportLuaEditor.h/.cpp  # Reads, modifies, validates export.lua
│   │   └── DCSIntegration.h/.cpp   # Orchestrates DCS integration steps
│   │
│   ├── gui/
│   │   ├── InstallerWizard.h/.cpp  # wxWizard container, page navigation
│   │   ├── pages/
│   │   │   ├── WelcomePage.h/.cpp
│   │   │   ├── LicensePage.h/.cpp
│   │   │   ├── InstallDirPage.h/.cpp
│   │   │   ├── DCSConfigPage.h/.cpp
│   │   │   ├── ComponentsPage.h/.cpp
│   │   │   ├── SummaryPage.h/.cpp
│   │   │   ├── ProgressPage.h/.cpp
│   │   │   └── CompletionPage.h/.cpp
│   │   └── InstallerTheme.h/.cpp   # Colors, fonts, branding constants
│   │
│   ├── logging/
│   │   ├── InstallLogger.h/.cpp    # Writes install_log.json
│   │   └── RollbackManager.h/.cpp  # Rollback action stack
│   │
│   └── resources/
│       ├── installer_icon.ico
│       ├── banner.bmp              # Top banner image for wizard pages
│       └── sidebar.bmp             # Left panel image (welcome/finish pages)
│
├── uninstaller/
│   ├── main_uninstaller.cpp        # WinMain entry point, uninstaller app
│   ├── UninstallerApp.h/.cpp       # wxApp subclass for uninstaller
│   ├── UninstallerApp.manifest     # UAC requireAdministrator
│   ├── uninstaller.rc
│   │
│   ├── engine/
│   │   ├── UninstallEngine.h/.cpp  # Orchestrates all removal steps
│   │   ├── InstallLogReader.h/.cpp # Reads install_log.json
│   │   └── (shares FileOps, RegistryManager, DCS modules via include)
│   │
│   └── gui/
│       ├── UninstallDialog.h/.cpp  # Main dialog: options + confirm/cancel
│       └── UninstallProgressDlg.h/.cpp
│
└── tests/
    ├── test_system_probe.cpp
    ├── test_registry_manager.cpp
    ├── test_export_lua_editor.cpp
    └── test_rollback_manager.cpp
```

---

## 2. CMakeLists.txt Skeleton

Ask the AI agent to generate a `CMakeLists.txt` with these requirements:

```cmake
# Targets to generate:
#   DiscoInstaller.exe   - links wxWidgets, shell32, advapi32, ole32, oleaut32
#   DiscoUninstaller.exe - same link requirements
#
# Compile flags:
#   /DUNICODE /D_UNICODE
#   /W4
#   Subsystem: WINDOWS (no console window)
#
# wxWidgets:
#   find_package(wxWidgets REQUIRED COMPONENTS core base adv)
#   Use wx-config or vcpkg wxwidgets
#
# Manifest embedding:
#   Each exe embeds its own .manifest (requireAdministrator)
#
# Resource compilation:
#   .rc files compile to .res and link in
```

---

## 3. Core Class Interfaces (Signatures for AI to implement)

### 3.1 InstallerConfig — shared data structure

```cpp
// installer/engine/InstallerConfig.h
// Plain data structure passed between engine and GUI

struct DCSInstance {
    std::wstring name;           // "DCS World" or "DCS World OpenBeta"
    std::wstring installPath;
    std::wstring savedGamesPath;
    bool         selected;       // User chose to integrate with this instance
};

struct ComponentSelection {
    bool coreApp       = true;   // Always true, required
    bool voiceEngine   = true;   // Always true, required
    bool documentation = true;
    bool devTools      = false;
};

struct ShortcutOptions {
    bool desktopShortcut   = true;
    bool startMenuFolder   = true;
    bool quickLaunch       = false;
};

struct InstallerConfig {
    // Populated by SystemProbe
    std::wstring  detectedOSVersion;
    bool          isAdmin            = false;
    bool          isX64              = false;
    uint64_t      availableDiskBytes = 0;
    uint64_t      requiredDiskBytes  = 0;

    // Populated by existing installation detection
    bool          existingInstallFound  = false;
    std::wstring  existingInstallPath;
    std::wstring  existingInstallVersion;
    bool          isUpgrade             = false;

    // User selections
    std::wstring  installPath = L"C:\\Program Files\\Disco Flight Assistant";
    ComponentSelection components;
    ShortcutOptions    shortcuts;
    std::vector<DCSInstance> dcsInstances;  // All detected; user marks selected=true

    // Install state
    bool          installationComplete = false;
    bool          rollbackPerformed    = false;
};
```

### 3.2 InstallEngine — orchestrator

```cpp
// installer/engine/InstallEngine.h

class InstallEngine {
public:
    explicit InstallEngine(InstallerConfig& config, InstallLogger& logger, RollbackManager& rollback);

    // Called sequentially by ProgressPage worker thread
    bool RunPreChecks();          // Section 1: system probe, detect existing, detect DCS
    bool RunBackup();             // Section 3.1: backup if upgrade
    bool RunFileInstallation();   // Section 3.2–3.5: copy files
    bool RunDCSIntegration();     // Section 4: export.lua modification
    bool RunSystemIntegration();  // Section 5: registry, shortcuts, firewall
    bool RunPostInstall();        // Section 6: verification, log

    // Progress callback — called by each step; GUI binds to this
    using ProgressCallback = std::function<void(int percent, const std::wstring& statusMsg)>;
    void SetProgressCallback(ProgressCallback cb);

    // Cancel support
    void RequestCancel();
    bool IsCancelled() const;

private:
    InstallerConfig&  m_config;
    InstallLogger&    m_logger;
    RollbackManager&  m_rollback;
    ProgressCallback  m_progressCb;
    std::atomic<bool> m_cancelRequested{false};
};
```

### 3.3 UninstallEngine — orchestrator

```cpp
// uninstaller/engine/UninstallEngine.h

enum class UninstallMode {
    Complete,          // Remove everything
    KeepUserData,      // Remove app but preserve configs/checklists
    DCSIntegrationOnly // Only remove export.lua entries
};

class UninstallEngine {
public:
    explicit UninstallEngine(UninstallMode mode, InstallLogger& logger);

    bool LoadInstallLog(const std::wstring& logPath);
    bool RemoveDCSIntegration();
    bool RemoveFiles();
    bool RemoveShortcuts();
    bool RemoveFirewallRules();
    bool RemoveRegistry();
    bool Verify();

    using ProgressCallback = std::function<void(int percent, const std::wstring& statusMsg)>;
    void SetProgressCallback(ProgressCallback cb);
    void RequestCancel();

private:
    UninstallMode     m_mode;
    InstallLogger&    m_logger;
    ProgressCallback  m_progressCb;
    std::atomic<bool> m_cancelRequested{false};
    // Populated from install_log.json:
    std::vector<std::wstring> m_installedFiles;
    std::vector<std::wstring> m_modifiedExportLuaPaths;
    std::wstring m_installDir;
};
```

---

## 4. Windows Manifest (Both Executables)

Create `InstallerApp.manifest` and `UninstallerApp.manifest` with identical content:

```xml
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
  <trustInfo xmlns="urn:schemas-microsoft-com:asm.v3">
    <security>
      <requestedPrivileges>
        <requestedExecutionLevel level="requireAdministrator" uiAccess="false"/>
      </requestedPrivileges>
    </security>
  </trustInfo>
  <compatibility xmlns="urn:schemas-microsoft-com:compatibility.v1">
    <application>
      <!-- Windows 10 and 11 -->
      <supportedOS Id="{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"/>
      <supportedOS Id="{1f676c76-80e1-4239-95bb-83d0f6d0da78}"/>
    </application>
  </compatibility>
</assembly>
```

---

## 5. Build Verification Checklist

After the AI agent scaffolds the project, verify:

- [ ] Both executables compile without errors
- [ ] Both executables show UAC elevation prompt on launch
- [ ] No console window appears (WINDOWS subsystem)
- [ ] wxWidgets `wxApp::OnInit()` runs successfully (shows a blank window)
- [ ] Icons appear in taskbar and titlebar
- [ ] Version info visible in file Properties → Details tab
