# Phase 3 of 8 — DCS Integration Engine
## DCSDetector · ExportLuaEditor · DCSIntegration

**Implement and test independently before wiring into the GUI.**

---

## 1. Overview

The DCS integration phase handles the most critical and fragile operation in the entire installer: safely modifying `Export.lua` files that may already contain entries from SRS, TrackIR, or other tools. A failed or corrupt modification can break DCS entirely for the user. Every operation must back up first and validate after.

---

## 2. DCSDetector

**File:** `installer/dcs/DCSDetector.h/.cpp`

### 2.1 Interface

```cpp
class DCSDetector {
public:
    // Populate the dcsInstances vector in config
    // Called by SystemProbe::DetectDCSInstallations()
    static void Detect(InstallerConfig& config);

private:
    static std::wstring GetUserSavedGamesRoot();
    static bool ProbeDCSAtPath(const std::wstring& installPath,
                                const std::wstring& savedGamesRoot,
                                DCSInstance& outInstance);
    static bool HasWritePermission(const std::wstring& path);
};
```

### 2.2 Detection Priority Order

```cpp
void DCSDetector::Detect(InstallerConfig& config) {
    std::wstring savedGamesRoot = GetUserSavedGamesRoot();

    // Step 1: Registry — Eagle Dynamics keys
    struct RegistryProbe {
        HKEY   root;
        const wchar_t* subKey;
        const wchar_t* valueName;
        const wchar_t* friendlyName;
        const wchar_t* savedGamesSuffix;  // "DCS" or "DCS.openbeta"
    };

    RegistryProbe probes[] = {
        { HKEY_LOCAL_MACHINE,
          L"SOFTWARE\\Eagle Dynamics\\DCS World",
          L"Path",
          L"DCS World",
          L"DCS" },
        { HKEY_LOCAL_MACHINE,
          L"SOFTWARE\\Eagle Dynamics\\DCS World OpenBeta",
          L"Path",
          L"DCS World OpenBeta",
          L"DCS.openbeta" },
        { HKEY_LOCAL_MACHINE,
          L"SOFTWARE\\WOW6432Node\\Eagle Dynamics\\DCS World",
          L"Path",
          L"DCS World",
          L"DCS" },
    };

    // Step 2: Filesystem fallbacks if registry misses
    const wchar_t* fallbackPaths[] = {
        L"C:\\Program Files\\Eagle Dynamics\\DCS World",
        L"C:\\Program Files\\Eagle Dynamics\\DCS World OpenBeta",
        L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\DCS World",
        nullptr
    };

    // Step 3: For each found instance, locate Saved Games
    // Use SHGetKnownFolderPath(FOLDERID_SavedGames) as the root
    // Then append "DCS" or "DCS.openbeta" based on which install variant
    // If both "DCS" and "DCS.openbeta" folders exist under Saved Games,
    // and they match an install found above, add both as separate instances
}
```

### 2.3 Saved Games Root Discovery

```cpp
std::wstring DCSDetector::GetUserSavedGamesRoot() {
    // Primary: SHGetKnownFolderPath with FOLDERID_SavedGames
    // This respects user-relocated shell folders (non-default paths)
    PWSTR path = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_SavedGames, 0, nullptr, &path))) {
        std::wstring result(path);
        CoTaskMemFree(path);
        return result;
    }
    // Fallback: %USERPROFILE%\Saved Games
    wchar_t profilePath[MAX_PATH];
    if (GetEnvironmentVariableW(L"USERPROFILE", profilePath, MAX_PATH) > 0) {
        return std::wstring(profilePath) + L"\\Saved Games";
    }
    return L"";
}
```

### 2.4 Write Permission Verification

```cpp
bool DCSDetector::HasWritePermission(const std::wstring& path) {
    // Attempt to create a temp file in the directory
    std::wstring testFile = path + L"\\.disco_write_test";
    HANDLE h = CreateFileW(testFile.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY |
                           FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    CloseHandle(h);
    return true;
}
```

---

## 3. ExportLuaEditor

**File:** `installer/dcs/ExportLuaEditor.h/.cpp`  
**Purpose:** The most critical file in the installer. Read, modify, and validate `Export.lua` safely.

### 3.1 Interface

```cpp
class ExportLuaEditor {
public:
    explicit ExportLuaEditor(InstallLogger& logger);

    enum class FileState {
        DoesNotExist,
        ExistsNoDiscoEntry,
        ExistsWithDiscoEntry,
        ExistsCorrupted
    };

    // Analyze the current state of an export.lua file
    FileState Analyze(const std::wstring& exportLuaPath);

    // Returns the backup path created
    std::wstring BackupFile(const std::wstring& exportLuaPath);

    // Installs Disco integration:
    //   - Creates file if DoesNotExist
    //   - Appends if ExistsNoDiscoEntry
    //   - Replaces entry if ExistsWithDiscoEntry
    // Returns false on failure; caller must restore backup
    bool Install(const std::wstring& exportLuaPath,
                 const std::wstring& discoInstallPath,
                 const std::wstring& discoVersion);

    // Removes Disco entry; preserves all other content
    bool Remove(const std::wstring& exportLuaPath);

    // Checks that the file has valid Lua syntax (basic heuristic check)
    bool ValidateLuaSyntax(const std::wstring& exportLuaPath);

private:
    InstallLogger& m_logger;

    // The sentinel comment that marks Disco's section
    // Must be unique and stable across versions
    static const wchar_t* DISCO_SECTION_BEGIN;  // L"-- [BEGIN] Disco Flight Assistant"
    static const wchar_t* DISCO_SECTION_END;    // L"-- [END] Disco Flight Assistant"

    std::wstring GenerateDiscoEntry(const std::wstring& installPath,
                                    const std::wstring& version);
    bool FindDiscoSection(const std::wstring& content,
                          size_t& outBeginPos, size_t& outEndPos);
};
```

### 3.2 Disco Entry Format

The entry written to `Export.lua` must look like this exactly:

```lua
-- [BEGIN] Disco Flight Assistant v1.0.0 (installed YYYY-MM-DD)
local DiscoExportPath = [[C:\Program Files\Disco Flight Assistant\bin\DiscoExport.lua]]
if lfs.attributes(DiscoExportPath, "mode") == "file" then
    local ok, err = pcall(dofile, DiscoExportPath)
    if not ok then
        log.write("Disco", log.ERROR, "Failed to load export: " .. tostring(err))
    end
else
    log.write("Disco", log.WARNING, "Export script not found: " .. DiscoExportPath)
end
-- [END] Disco Flight Assistant
```

Key design decisions:
- Uses `[[...]]` Lua long string for the path to avoid backslash escape issues
- `pcall` wrapper prevents Disco errors from crashing DCS's export chain
- Guard check (`lfs.attributes`) prevents errors if Disco is removed but export.lua wasn't cleaned
- `log.write` uses DCS's native logging, visible in `dcs.log`
- Section markers make reliable find/replace possible across versions

### 3.3 File State Analysis Logic

```cpp
ExportLuaEditor::FileState ExportLuaEditor::Analyze(const std::wstring& path) {
    // Check existence
    if (!PathFileExistsW(path.c_str())) return FileState::DoesNotExist;

    // Read file
    std::wifstream f(path);
    if (!f.is_open()) return FileState::ExistsCorrupted;
    std::wstring content((std::istreambuf_iterator<wchar_t>(f)),
                          std::istreambuf_iterator<wchar_t>());

    // Check for Disco sentinel
    if (content.find(DISCO_SECTION_BEGIN) != std::wstring::npos)
        return FileState::ExistsWithDiscoEntry;

    // Basic sanity: file should not be completely empty if it exists
    // but we allow an empty file (DCS creates it sometimes)
    return FileState::ExistsNoDiscoEntry;
}
```

### 3.4 Install Logic

```cpp
bool ExportLuaEditor::Install(const std::wstring& path,
                               const std::wstring& installPath,
                               const std::wstring& version) {
    FileState state = Analyze(path);
    std::wstring entry = GenerateDiscoEntry(installPath, version);

    if (state == FileState::DoesNotExist) {
        // Ensure Scripts\ directory exists
        std::wstring dir = path.substr(0, path.find_last_of(L'\\'));
        CreateDirectoryW(dir.c_str(), nullptr);

        // Write new file with header comment + entry
        std::wofstream f(path);
        if (!f.is_open()) return false;
        f << L"-- DCS World Export.lua\n";
        f << L"-- Created by Disco Flight Assistant installer\n\n";
        f << entry;
        return true;
    }

    if (state == FileState::ExistsNoDiscoEntry) {
        // Append to existing file
        std::wofstream f(path, std::ios::app);
        if (!f.is_open()) return false;
        f << L"\n" << entry;
        return true;
    }

    if (state == FileState::ExistsWithDiscoEntry) {
        // Read full content, locate section, replace it
        std::wifstream fin(path);
        if (!fin.is_open()) return false;
        std::wstring content((std::istreambuf_iterator<wchar_t>(fin)),
                              std::istreambuf_iterator<wchar_t>());
        fin.close();

        size_t beginPos, endPos;
        if (!FindDiscoSection(content, beginPos, endPos)) return false;

        // Replace from beginPos to endPos (inclusive of END sentinel line)
        content.replace(beginPos, endPos - beginPos, entry);

        std::wofstream fout(path);
        if (!fout.is_open()) return false;
        fout << content;
        return true;
    }

    return false;
}
```

### 3.5 Remove Logic

```cpp
bool ExportLuaEditor::Remove(const std::wstring& path) {
    if (Analyze(path) == FileState::DoesNotExist) return true;  // Nothing to do

    std::wifstream fin(path);
    if (!fin.is_open()) return false;
    std::wstring content((std::istreambuf_iterator<wchar_t>(fin)),
                          std::istreambuf_iterator<wchar_t>());
    fin.close();

    size_t beginPos, endPos;
    if (!FindDiscoSection(content, beginPos, endPos)) {
        m_logger.Log(L"No Disco section found; nothing to remove");
        return true;  // Not an error
    }

    // Remove the section, trim any resulting double blank lines
    content.erase(beginPos, endPos - beginPos);

    // Clean up extra blank lines left at erasure point (max 2 consecutive newlines)
    // [implement cleanup logic here]

    std::wofstream fout(path);
    if (!fout.is_open()) return false;
    fout << content;
    return ValidateLuaSyntax(path);
}
```

### 3.6 Basic Lua Syntax Validation

Since the installer cannot embed a full Lua runtime, perform heuristic checks:

```cpp
bool ExportLuaEditor::ValidateLuaSyntax(const std::wstring& path) {
    // Read file
    std::wifstream f(path);
    std::wstring content((std::istreambuf_iterator<wchar_t>(f)),
                          std::istreambuf_iterator<wchar_t>());

    // Rule 1: Count function/end pairs (very basic; catches catastrophic truncation)
    // Rule 2: No unmatched [[ or ]] in non-comment/non-string context
    // Rule 3: File is not empty (unless it was empty before)
    // Rule 4: Disco BEGIN sentinel has a matching END sentinel

    bool hasBegin = content.find(DISCO_SECTION_BEGIN) != std::wstring::npos;
    bool hasEnd   = content.find(DISCO_SECTION_END)   != std::wstring::npos;

    if (hasBegin != hasEnd) {
        m_logger.LogError(L"Mismatched Disco section sentinels in Export.lua");
        return false;
    }

    // Check for the pcall wrapper structure if Disco entry is present
    if (hasBegin) {
        if (content.find(L"pcall") == std::wstring::npos) {
            m_logger.LogError(L"Disco entry is malformed (missing pcall)");
            return false;
        }
    }

    return true;
}
```

---

## 4. DCSIntegration Orchestrator

**File:** `installer/dcs/DCSIntegration.h/.cpp`

### 4.1 Install Flow

```cpp
bool DCSIntegration::RunInstall(InstallerConfig& config,
                                 InstallLogger& logger,
                                 RollbackManager& rollback) {
    ExportLuaEditor editor(logger);

    for (auto& instance : config.dcsInstances) {
        if (!instance.selected) continue;

        std::wstring exportLuaPath =
            instance.savedGamesPath + L"\\Scripts\\Export.lua";

        // Log which instance we're processing
        logger.Log(L"Processing DCS instance: " + instance.name);
        logger.Log(L"Export.lua path: " + exportLuaPath);

        // Backup if file exists (even if no Disco entry)
        std::wstring backupPath;
        if (PathFileExistsW(exportLuaPath.c_str())) {
            backupPath = editor.BackupFile(exportLuaPath);
            if (backupPath.empty()) {
                logger.LogError(L"Failed to backup Export.lua");
                return false;
            }
            logger.Log(L"Backup created: " + backupPath);
            // Register rollback: restore backup on failure
            rollback.Push([=]() {
                CopyFileW(backupPath.c_str(), exportLuaPath.c_str(), FALSE);
            });
        }

        // Perform install
        if (!editor.Install(exportLuaPath, config.installPath, DISCO_VERSION)) {
            logger.LogError(L"Failed to modify Export.lua");
            return false;  // Rollback will restore backup
        }

        // Validate
        if (!editor.ValidateLuaSyntax(exportLuaPath)) {
            logger.LogError(L"Export.lua validation failed after modification");
            return false;  // Rollback will restore backup
        }

        // Log success; store path for uninstaller
        logger.LogDCSIntegration(instance.savedGamesPath, exportLuaPath, backupPath);
    }

    return true;
}
```

### 4.2 Uninstall Flow

```cpp
bool DCSIntegration::RunUninstall(const std::vector<std::wstring>& exportLuaPaths,
                                   InstallLogger& logger) {
    ExportLuaEditor editor(logger);

    for (const auto& path : exportLuaPaths) {
        logger.Log(L"Removing Disco from: " + path);

        // Backup current state
        std::wstring backup = editor.BackupFile(path);
        logger.Log(L"Backup: " + backup);

        if (!editor.Remove(path)) {
            logger.LogError(L"Failed to remove Disco from: " + path);
            // Restore backup
            if (!backup.empty())
                CopyFileW(backup.c_str(), path.c_str(), FALSE);
            // Continue to next instance (don't abort entire uninstall)
        }
    }
    return true;
}
```

---

## 5. Testing ExportLuaEditor

Create `tests/test_export_lua.cpp` with these test scenarios:

```
Scenario 1: Install into non-existent Export.lua
  - Call Install() with a path that doesn't exist
  - Verify file created with correct content
  - Verify ValidateLuaSyntax() returns true

Scenario 2: Install into existing Export.lua with SRS entry (no Disco)
  - Create a test Export.lua with a realistic SRS entry
  - Call Install()
  - Verify SRS entry is still present
  - Verify Disco entry appended after SRS
  - Verify sentinels are correct
  - Verify ValidateLuaSyntax() returns true

Scenario 3: Upgrade — Install into Export.lua that already has Disco entry
  - Create test Export.lua with Disco v0.9 entry
  - Call Install() with v1.0
  - Verify old entry replaced
  - Verify version updated in sentinel comment
  - Verify no duplicate sections

Scenario 4: Remove Disco entry, preserve SRS entry
  - Create test Export.lua with both SRS and Disco entries
  - Call Remove()
  - Verify SRS entry still present
  - Verify Disco section gone
  - Verify no extra blank lines
  - Verify ValidateLuaSyntax() returns true

Scenario 5: Remove on file with only Disco entry
  - Offer option to delete the file entirely

Scenario 6: Corrupted Export.lua
  - Create malformed content
  - Verify Analyze() returns ExistsCorrupted
  - Verify Install() returns false and doesn't corrupt further
```
