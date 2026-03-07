# Phase 2 of 8 — Core Engine Implementation
## SystemProbe · RegistryManager · FileOperations · InstallEngine

**Implement before GUI. All classes are testable from a console test harness.**

---

## 1. SystemProbe

**File:** `installer/engine/SystemProbe.h/.cpp`  
**Purpose:** Collects all system facts needed before showing the GUI.

### 1.1 Methods to Implement

```cpp
class SystemProbe {
public:
    // Returns false if the system cannot run the installer at all
    bool Probe(InstallerConfig& config);

private:
    bool CheckWindowsVersion(InstallerConfig& config);
    bool CheckAdminPrivileges(InstallerConfig& config);
    bool CheckArchitecture(InstallerConfig& config);
    bool CheckDiskSpace(InstallerConfig& config, const std::wstring& targetDrive);
    bool DetectExistingInstallation(InstallerConfig& config);
    void DetectDCSInstallations(InstallerConfig& config);  // Fills dcsInstances vector
    void CheckConflicts(InstallerConfig& config);
};
```

### 1.2 Windows Version Check

```cpp
// Use RtlGetVersion (avoids compatibility shim that breaks VerifyVersionInfo)
// Minimum: Windows 10 build 17763 (1809)
// Store result in config.detectedOSVersion as human-readable string

#include <windows.h>
#include <winternl.h>

typedef NTSTATUS(WINAPI* RtlGetVersionPtr)(PRTL_OSVERSIONINFOW);

bool SystemProbe::CheckWindowsVersion(InstallerConfig& config) {
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    auto fn = (RtlGetVersionPtr)GetProcAddress(ntdll, "RtlGetVersion");
    RTL_OSVERSIONINFOW osvi = {};
    osvi.dwOSVersionInfoSize = sizeof(osvi);
    fn(&osvi);
    // Require major >= 10
    // Store "Windows 10 (Build XXXXX)" in config
    // Return false if below minimum
}
```

### 1.3 Admin Privileges Check

```cpp
// Use CheckTokenMembership against BUILTIN\Administrators SID
// If not admin, the manifest will have already triggered UAC elevation,
// so this is a belt-and-suspenders check
bool SystemProbe::CheckAdminPrivileges(InstallerConfig& config) {
    BOOL isAdmin = FALSE;
    PSID adminGroup = nullptr;
    SID_IDENTIFIER_AUTHORITY ntAuthority = SECURITY_NT_AUTHORITY;
    AllocateAndInitializeSid(&ntAuthority, 2,
        SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS,
        0,0,0,0,0,0, &adminGroup);
    CheckTokenMembership(nullptr, adminGroup, &isAdmin);
    FreeSid(adminGroup);
    config.isAdmin = (isAdmin == TRUE);
    return config.isAdmin;
}
```

### 1.4 Disk Space Check

```cpp
// GetDiskFreeSpaceExW on the target drive letter
// config.requiredDiskBytes = sum of all files to install (hardcode estimate initially)
// config.availableDiskBytes = from GetDiskFreeSpaceExW
bool SystemProbe::CheckDiskSpace(InstallerConfig& config, const std::wstring& targetDrive) {
    ULARGE_INTEGER freeBytesAvailable, totalBytes, totalFreeBytes;
    GetDiskFreeSpaceExW(targetDrive.c_str(), &freeBytesAvailable, &totalBytes, &totalFreeBytes);
    config.availableDiskBytes = freeBytesAvailable.QuadPart;
    return config.availableDiskBytes >= config.requiredDiskBytes;
}
```

### 1.5 Existing Installation Detection

```cpp
// Check HKLM\Software\Disco Flight Assistant\InstallPath
// If found, read Version value too
// Set config.existingInstallFound, existingInstallPath, existingInstallVersion
// Set config.isUpgrade = (existingInstallFound && version < current installer version)
void SystemProbe::DetectExistingInstallation(InstallerConfig& config) {
    // Use RegistryManager::ReadString(HKLM, L"Software\\Disco Flight Assistant", L"InstallPath")
    // Use RegistryManager::ReadString(HKLM, L"Software\\Disco Flight Assistant", L"Version")
}
```

### 1.6 DCS Installation Detection

```cpp
// Probe in this priority order:
//   1. HKLM\Software\Eagle Dynamics\DCS World   → InstallDir value
//   2. HKLM\Software\Eagle Dynamics\DCS World OpenBeta → InstallDir value
//   3. Known filesystem paths (hardcoded fallbacks)
//   4. Steam registry: HKLM\Software\Valve\Steam\InstallPath → steamapps\common\DCS World

// For each DCS found, locate Saved Games:
//   HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Shell Folders → {BB06C0E4...} (user's Saved Games)
//   Append "DCS" or "DCS.openbeta"
//   Verify directory exists and is writable

// Paths to check if registry fails:
const wchar_t* FALLBACK_DCS_PATHS[] = {
    L"C:\\Program Files\\Eagle Dynamics\\DCS World",
    L"C:\\Program Files\\Eagle Dynamics\\DCS World OpenBeta",
    L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\DCS World",
    nullptr
};
```

---

## 2. RegistryManager

**File:** `installer/engine/RegistryManager.h/.cpp`  
**Purpose:** All registry operations with consistent error handling.

### 2.1 Interface

```cpp
class RegistryManager {
public:
    // Read
    static bool KeyExists(HKEY root, const std::wstring& subKey);
    static bool ReadString(HKEY root, const std::wstring& subKey,
                           const std::wstring& valueName, std::wstring& outValue);
    static bool ReadDword(HKEY root, const std::wstring& subKey,
                          const std::wstring& valueName, DWORD& outValue);

    // Write (installer)
    static bool WriteString(HKEY root, const std::wstring& subKey,
                            const std::wstring& valueName, const std::wstring& value);
    static bool WriteDword(HKEY root, const std::wstring& subKey,
                           const std::wstring& valueName, DWORD value);

    // Delete
    static bool DeleteKey(HKEY root, const std::wstring& subKey);
    static bool DeleteValue(HKEY root, const std::wstring& subKey,
                            const std::wstring& valueName);

    // Enumerate
    static std::vector<std::wstring> EnumerateSubKeys(HKEY root, const std::wstring& subKey);
};
```

### 2.2 Windows Uninstall Registry Keys to Write

The following values must be written under:  
`HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\DiscoFlightAssistant`

| Value Name | Type | Content |
|---|---|---|
| `DisplayName` | REG_SZ | `Disco Flight Assistant` |
| `DisplayVersion` | REG_SZ | e.g. `1.0.0` |
| `Publisher` | REG_SZ | Your name/org |
| `InstallLocation` | REG_SZ | `config.installPath` |
| `UninstallString` | REG_SZ | `"<InstallPath>\bin\DiscoUninstaller.exe"` |
| `DisplayIcon` | REG_SZ | `"<InstallPath>\bin\DiscoFlightAssistant.exe",0` |
| `EstimatedSize` | REG_DWORD | size in KB |
| `InstallDate` | REG_SZ | `YYYYMMDD` format |
| `HelpLink` | REG_SZ | documentation URL |
| `NoModify` | REG_DWORD | `1` |
| `NoRepair` | REG_DWORD | `1` |

These are also written under:  
`HKLM\SOFTWARE\Disco Flight Assistant`

| Value Name | Type | Content |
|---|---|---|
| `InstallPath` | REG_SZ | `config.installPath` |
| `Version` | REG_SZ | version string |
| `InstallDate` | REG_SZ | `YYYYMMDD` |
| `DCSPaths` | REG_MULTI_SZ | all integrated Saved Games paths |

---

## 3. FileOperations

**File:** `installer/engine/FileOperations.h/.cpp`  
**Purpose:** File/directory operations that register undo actions with RollbackManager.

### 3.1 Interface

```cpp
class FileOperations {
public:
    explicit FileOperations(RollbackManager& rollback, InstallLogger& logger);

    // Creates directory; registers rollback to remove it if empty
    bool CreateDir(const std::wstring& path);

    // Copies file; registers rollback to delete destination
    bool CopyFile(const std::wstring& src, const std::wstring& dst);

    // Copies entire directory tree
    bool CopyDirTree(const std::wstring& srcDir, const std::wstring& dstDir);

    // Creates a timestamped backup copy of a file
    // Returns backup path (used by DCS integration and upgrade backup)
    std::wstring BackupFile(const std::wstring& filePath);

    // Deletes file; if locked, schedules via MoveFileExW MOVEFILE_DELAY_UNTIL_REBOOT
    bool DeleteFile(const std::wstring& path, bool scheduleIfLocked = true);

    // Removes directory if empty
    bool RemoveEmptyDir(const std::wstring& path);

    // Sets file as read-only or read-write
    bool SetReadOnly(const std::wstring& path, bool readOnly);

private:
    RollbackManager& m_rollback;
    InstallLogger&   m_logger;
};
```

### 3.2 Directory Structure to Create

When `RunFileInstallation()` is called, create this layout under `config.installPath`:

```
<InstallPath>/
├── bin/
│   ├── DiscoFlightAssistant.exe
│   └── DiscoUninstaller.exe          ← copy uninstaller here
├── lib/
│   ├── wxbase*.dll
│   ├── wxmsw*.dll
│   └── (all voice engine / audio DLLs)
├── data/
│   ├── intents/
│   ├── patterns/
│   ├── checklists/
│   ├── sequences/
│   └── *_CommandTable.json
├── config/
│   └── disco_default.cfg             ← template; copy to user_config if fresh install
├── docs/
│   └── (documentation files)
└── logs/                             ← empty dir; app writes here at runtime
```

### 3.3 Upgrade Backup Logic

```cpp
// Before overwriting files in an upgrade:
// 1. Create: <InstallPath>\backup\YYYY-MM-DD_HH-MM-SS\
// 2. Copy: config/, data/ subdirectories only (not bin/ or lib/)
// 3. Log backup path so user can find it
// 4. On rollback failure: restore from this backup
```

---

## 4. ShortcutManager

**File:** `installer/engine/ShortcutManager.h/.cpp`  
**Purpose:** Create and remove Windows shell shortcuts (.lnk files).

### 4.1 Implementation Notes

```cpp
// Use IShellLink COM interface + IPersistFile
// Required headers: shlobj.h, shobjidl.h
// Required libs: shell32.lib, ole32.lib

class ShortcutManager {
public:
    // Creates a .lnk file at linkPath pointing to targetPath
    static bool CreateShortcut(
        const std::wstring& linkPath,      // Full path to .lnk file to create
        const std::wstring& targetPath,    // Exe to point to
        const std::wstring& arguments,     // Command line args (may be empty)
        const std::wstring& workingDir,    // Working directory
        const std::wstring& description,   // Tooltip text
        const std::wstring& iconPath,      // Path to ico or exe for icon
        int iconIndex = 0
    );

    static bool DeleteShortcut(const std::wstring& linkPath);
};

// Paths to create shortcuts at:
// Desktop:    SHGetKnownFolderPath(FOLDERID_Desktop, ...)  + L"\\Disco Flight Assistant.lnk"
// Start Menu: SHGetKnownFolderPath(FOLDERID_CommonPrograms,...) + L"\\Disco Flight Assistant\\Disco Flight Assistant.lnk"
// Uninstaller Start Menu entry:
//             FOLDERID_CommonPrograms + L"\\Disco Flight Assistant\\Uninstall Disco Flight Assistant.lnk"
```

---

## 5. FirewallManager

**File:** `installer/engine/FirewallManager.h/.cpp`  
**Purpose:** Add/remove Windows Firewall rules for DCS UDP communication.

### 5.1 Implementation Notes

```cpp
// Use INetFwPolicy2 COM interface
// Required headers: netfw.h
// Required libs: ole32.lib

class FirewallManager {
public:
    // Adds inbound + outbound allow rules for the Disco executable
    // Rule name: "Disco Flight Assistant"
    static bool AddApplicationRule(
        const std::wstring& exePath,
        const std::wstring& ruleName,
        const std::wstring& description
    );

    // Removes rules by name
    static bool RemoveRule(const std::wstring& ruleName);

    static bool RuleExists(const std::wstring& ruleName);
};
```

---

## 6. DependencyChecker

**File:** `installer/engine/DependencyChecker.h/.cpp`  
**Purpose:** Verify Visual C++ Redistributable is present.

### 6.1 Logic

```cpp
class DependencyChecker {
public:
    struct VCRedistInfo {
        bool found = false;
        std::wstring version;
    };

    // Check: HKLM\SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64 → Installed == 1
    // Also check: HKLM\SOFTWARE\WOW6432Node\Microsoft\VisualStudio\14.0\VC\Runtimes\x64
    static VCRedistInfo CheckVCRedist2019x64();

    // If not found, installer should offer to install bundled VCRedist
    // Bundle vc_redist.x64.exe in resources and run it silently:
    //   vc_redist.x64.exe /quiet /norestart
    static bool InstallBundledVCRedist(const std::wstring& redristExePath);
};
```

---

## 7. InstallEngine — Full Orchestration

**File:** `installer/engine/InstallEngine.h/.cpp`

### 7.1 RunFileInstallation() Step Breakdown

```
Progress 0%:   Begin file installation
Progress 5%:   Create directory structure
Progress 10%:  Install VCRedist if needed
Progress 15%:  Copy main executable to bin/
Progress 25%:  Copy DLLs to lib/
Progress 45%:  Copy data files (intents, patterns, checklists, etc.)
Progress 55%:  Copy config templates
Progress 60%:  Copy documentation (if selected)
Progress 65%:  Copy developer tools (if selected)
Progress 70%:  Copy uninstaller to bin/
Progress 75%:  Set file permissions
Progress 80%:  [Reserved for DCS Integration — see Phase 3]
Progress 90%:  [Reserved for System Integration — see Phase 5]
Progress 100%: Complete
```

### 7.2 Error Handling Pattern

Every engine method must follow this pattern:

```cpp
bool InstallEngine::RunFileInstallation() {
    try {
        m_progressCb(5, L"Creating installation directories...");
        if (!m_fileOps.CreateDir(m_config.installPath + L"\\bin")) {
            m_logger.LogError(L"Failed to create bin directory");
            return false;  // Caller triggers rollback
        }
        // ... continue steps ...
        return true;
    } catch (const std::exception& ex) {
        m_logger.LogException(ex.what());
        return false;
    }
}
```

### 7.3 Cancel Handling

```cpp
// Check m_cancelRequested at the start of each major step
// If true, return false with a "Cancelled by user" log entry
// Caller (ProgressPage) will trigger rollback on false return
```

---

## 8. Unit Test Harness

Create `tests/test_engine.cpp` with a `main()` that exercises each component:

```cpp
// This is a console app for testing — not part of the installer build
// Build separately: add a second CMake target "InstallerTests"

int main() {
    InstallerConfig config;
    InstallLogger logger("test_log.json");
    RollbackManager rollback;

    SystemProbe probe;
    probe.Probe(config);

    std::wcout << L"OS: " << config.detectedOSVersion << L"\n";
    std::wcout << L"Admin: " << config.isAdmin << L"\n";
    std::wcout << L"x64: " << config.isX64 << L"\n";
    std::wcout << L"DCS instances found: " << config.dcsInstances.size() << L"\n";
    for (auto& dcs : config.dcsInstances) {
        std::wcout << L"  " << dcs.name << L" at " << dcs.installPath << L"\n";
        std::wcout << L"  Saved Games: " << dcs.savedGamesPath << L"\n";
    }

    // Test registry read
    std::wstring existingPath;
    if (RegistryManager::ReadString(HKEY_LOCAL_MACHINE,
        L"Software\\Disco Flight Assistant", L"InstallPath", existingPath)) {
        std::wcout << L"Existing install: " << existingPath << L"\n";
    }

    return 0;
}
```
