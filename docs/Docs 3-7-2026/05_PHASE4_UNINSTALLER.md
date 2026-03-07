# Phase 5 of 8 — Uninstaller
## UninstallDialog · UninstallEngine · UninstallProgressDlg

---

## 1. Overview

The uninstaller is a **separate executable** (`DiscoUninstaller.exe`) copied into `<InstallPath>\bin\` during installation. Its path is registered in the Windows Uninstall registry key, so Windows Settings → Apps → Installed Apps launches it directly.

The uninstaller reads `install_log.json` from the installation directory to know exactly what was installed and where. It does **not** hardcode any paths.

---

## 2. UninstallerApp Entry Point

**File:** `uninstaller/UninstallerApp.h/.cpp`

```cpp
class UninstallerApp : public wxApp {
public:
    bool OnInit() override;
    int  OnExit() override;

private:
    std::wstring FindInstallLog();
};

bool UninstallerApp::OnInit() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    // 1. Locate install_log.json
    //    Primary:  directory containing this executable
    //    Fallback: read InstallPath from registry
    std::wstring logPath = FindInstallLog();
    if (logPath.empty()) {
        wxMessageBox(
            L"Installation log not found.\n"
            L"The installation may be corrupted.\n"
            L"You can manually remove the application files and registry entries.",
            L"Disco Flight Assistant Uninstaller",
            wxOK | wxICON_ERROR);
        return false;
    }

    // 2. Show uninstall dialog (modal)
    UninstallDialog dlg(nullptr, logPath);
    dlg.ShowModal();

    return false;  // No main window loop
}

std::wstring UninstallerApp::FindInstallLog() {
    // Try: same directory as this exe
    wchar_t exePath[MAX_PATH];
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    std::wstring dir = std::wstring(exePath).substr(0, std::wstring(exePath).rfind(L'\\'));
    // Uninstaller is in bin\, log is in parent
    std::wstring logPath = dir + L"\\..\\install_log.json";
    if (PathFileExistsW(logPath.c_str())) return logPath;

    // Try: read from registry
    std::wstring installPath;
    if (RegistryManager::ReadString(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\Disco Flight Assistant", L"InstallPath", installPath)) {
        logPath = installPath + L"\\install_log.json";
        if (PathFileExistsW(logPath.c_str())) return logPath;
    }

    return L"";
}
```

---

## 3. UninstallDialog

**File:** `uninstaller/gui/UninstallDialog.h/.cpp`

### 3.1 Layout

```
┌──────────────────────────────────────────────────┐
│  Disco Flight Assistant — Uninstall              │
├──────────────────────────────────────────────────┤
│                                                  │
│  Version: 1.0.0    Installed: 2025-03-01         │
│  Location: C:\Program Files\Disco Flight Asst    │
│                                                  │
│  ──────────────────────────────────────────────  │
│  Uninstall Options:                              │
│                                                  │
│  ● Complete uninstall (remove everything)        │
│  ○ Keep my settings and custom checklists        │
│  ○ Remove DCS integration only                   │
│                                                  │
│  ──────────────────────────────────────────────  │
│                                                  │
│  ⚠ This action cannot be undone.                │
│                                                  │
│  [Uninstall]                      [Cancel]       │
└──────────────────────────────────────────────────┘
```

### 3.2 Implementation

```cpp
class UninstallDialog : public wxDialog {
public:
    UninstallDialog(wxWindow* parent, const std::wstring& logPath);

private:
    std::wstring  m_logPath;
    wxRadioButton* m_completeRadio;
    wxRadioButton* m_keepDataRadio;
    wxRadioButton* m_dcsOnlyRadio;
    wxStaticText*  m_versionLabel;
    wxStaticText*  m_locationLabel;
    wxButton*      m_uninstallBtn;
    wxButton*      m_cancelBtn;

    void OnUninstall(wxCommandEvent& evt);
    void OnCancel(wxCommandEvent& evt);

    void LoadInstalledInfo();   // Reads log, fills version/location labels
    UninstallMode GetSelectedMode() const;
};

void UninstallDialog::OnUninstall(wxCommandEvent&) {
    // Confirmation prompt
    int confirm = wxMessageBox(
        L"Are you sure you want to uninstall Disco Flight Assistant?\n"
        L"This action cannot be undone.",
        L"Confirm Uninstall",
        wxYES_NO | wxICON_WARNING | wxNO_DEFAULT);

    if (confirm != wxYES) return;

    // Disable buttons, transition to progress dialog
    m_uninstallBtn->Enable(false);
    m_cancelBtn->Enable(false);

    UninstallMode mode = GetSelectedMode();

    // Show progress dialog (modeless child of this dialog)
    UninstallProgressDlg* progressDlg = new UninstallProgressDlg(this, m_logPath, mode);
    progressDlg->Show();
    progressDlg->StartUninstall();
}
```

---

## 4. UninstallProgressDlg

**File:** `uninstaller/gui/UninstallProgressDlg.h/.cpp`

### 4.1 Layout

```
┌──────────────────────────────────────────────────┐
│  Uninstalling Disco Flight Assistant...          │
├──────────────────────────────────────────────────┤
│                                                  │
│  [████████████░░░░░░░░░] 55%                     │
│                                                  │
│  Removing DCS integration...                     │
│                                                  │
│  ┌────────────────────────────────────────────┐  │
│  │ Removed: Export.lua entry (DCS World)      │  │
│  │ Removed: C:\Program Files\Disco\bin\...    │  │
│  │ ...                                        │  │
│  └────────────────────────────────────────────┘  │
│                                                  │
│  [Cancel]                                        │
└──────────────────────────────────────────────────┘
```

### 4.2 Implementation Pattern

Mirrors ProgressPage from the installer:

```cpp
class UninstallProgressDlg : public wxDialog {
public:
    UninstallProgressDlg(wxWindow* parent,
                          const std::wstring& logPath,
                          UninstallMode mode);

    void StartUninstall();

private:
    wxGauge*       m_gauge;
    wxStaticText*  m_statusText;
    wxTextCtrl*    m_logOutput;
    wxButton*      m_cancelBtn;

    std::unique_ptr<UninstallEngine> m_engine;
    std::thread    m_workerThread;

    void OnProgress(int percent, const wxString& msg);
    void OnUninstallComplete(bool success);
};

void UninstallProgressDlg::StartUninstall() {
    m_workerThread = std::thread([this]() {
        bool ok = true;
        ok = ok && m_engine->RemoveDCSIntegration();
        ok = ok && m_engine->RemoveFiles();
        ok = ok && m_engine->RemoveShortcuts();
        ok = ok && m_engine->RemoveFirewallRules();
        ok = ok && m_engine->RemoveRegistry();  // Must be last
        ok =       m_engine->Verify();          // Log only; don't fail on verify errors

        CallAfter([this, ok]() { OnUninstallComplete(ok); });
    });
    m_workerThread.detach();
}
```

---

## 5. UninstallEngine

**File:** `uninstaller/engine/UninstallEngine.h/.cpp`

### 5.1 Load Install Log

```cpp
bool UninstallEngine::LoadInstallLog(const std::wstring& logPath) {
    // Parse install_log.json
    // Populate:
    //   m_installDir              (string)
    //   m_installedFiles          (array of strings — full paths)
    //   m_modifiedExportLuaPaths  (array of strings)
    //   m_createdRegistryKeys     (array of {root, subkey} objects)
    //   m_createdShortcuts        (array of strings — .lnk paths)
    //   m_firewallRuleName        (string)
    // Return false if log cannot be parsed
}
```

### 5.2 RemoveFiles()

```cpp
bool UninstallEngine::RemoveFiles() {
    // If mode == KeepUserData:
    //   Skip files in config/ directory
    //   Skip files in data/ that match custom checklist/sequence pattern

    for (const auto& filePath : m_installedFiles) {
        if (m_mode == UninstallMode::KeepUserData && IsUserDataFile(filePath))
            continue;

        if (!DeleteFileW(filePath.c_str())) {
            DWORD err = GetLastError();
            if (err == ERROR_SHARING_VIOLATION || err == ERROR_LOCK_VIOLATION) {
                // Schedule for deletion on next reboot
                MoveFileExW(filePath.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
                m_logger.Log(L"Scheduled for reboot deletion: " + filePath);
            } else {
                m_logger.LogError(L"Failed to delete: " + filePath);
                // Continue — don't abort entire uninstall
            }
        } else {
            m_logger.Log(L"Removed: " + filePath);
        }
        m_progressCb(/* calculate percent */, L"Removing: " + filePath);
    }

    // Remove empty directories (bottom-up)
    RemoveEmptySubdirs(m_installDir);

    // If Complete mode and dir is now empty, remove install dir itself
    if (m_mode == UninstallMode::Complete) {
        RemoveDirectoryW(m_installDir.c_str());
    }

    return true;
}
```

### 5.3 RemoveRegistry()

```cpp
bool UninstallEngine::RemoveRegistry() {
    // Order matters: remove app keys before uninstall entry
    // (so if process is interrupted, the app still shows up in Programs list
    //  with a partially-cleaned state, rather than disappearing with orphaned files)

    // 1. Remove HKLM\SOFTWARE\Disco Flight Assistant
    RegistryManager::DeleteKey(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Disco Flight Assistant");

    // 2. Remove HKCU\SOFTWARE\Disco Flight Assistant (if exists)
    RegistryManager::DeleteKey(HKEY_CURRENT_USER, L"SOFTWARE\\Disco Flight Assistant");

    // 3. Remove uninstall entry (this removes app from Settings → Apps)
    RegistryManager::DeleteKey(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\DiscoFlightAssistant");

    return true;
}
```

### 5.4 Verify()

```cpp
bool UninstallEngine::Verify() {
    bool clean = true;

    // Check install directory
    if (PathFileExistsW(m_installDir.c_str())) {
        m_logger.Log(L"Warning: Install directory still exists (may contain user data)");
    }

    // Check registry
    if (RegistryManager::KeyExists(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Disco Flight Assistant")) {
        m_logger.LogError(L"Warning: App registry key still present");
        clean = false;
    }

    // Check DCS export.lua files
    for (const auto& luaPath : m_modifiedExportLuaPaths) {
        ExportLuaEditor editor(m_logger);
        if (editor.Analyze(luaPath) == ExportLuaEditor::FileState::ExistsWithDiscoEntry) {
            m_logger.LogError(L"Warning: Disco entry still in: " + luaPath);
            clean = false;
        }
    }

    m_logger.Log(clean ? L"Uninstall verification: CLEAN" : L"Uninstall verification: WARNINGS");
    return true;  // Always return true — verification is informational only
}
```

---

## 6. Self-Deletion of Uninstaller

The uninstaller cannot delete itself while it's running. Use the classic batch file trick:

```cpp
void UninstallEngine::ScheduleSelfDeletion(const std::wstring& uninstallerPath) {
    // Write a temp .bat file that:
    //   1. Waits for this process to exit (ping loop)
    //   2. Deletes the uninstaller exe
    //   3. Deletes the bat file itself

    std::wstring batPath = std::filesystem::temp_directory_path().wstring()
                         + L"\\disco_cleanup.bat";
    std::wofstream bat(batPath);
    bat << L"@echo off\n";
    bat << L":wait\n";
    bat << L"ping -n 2 127.0.0.1 > nul\n";
    bat << L"del /f \"" << uninstallerPath << L"\" > nul 2>&1\n";
    bat << L"if exist \"" << uninstallerPath << L"\" goto wait\n";
    bat << L"del /f \"%~f0\"\n";
    bat.close();

    // Run it hidden and detached
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};
    std::wstring cmd = L"cmd.exe /c \"" + batPath + L"\"";
    std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(L'\0');
    CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE,
                   CREATE_NEW_CONSOLE | DETACHED_PROCESS, nullptr, nullptr, &si, &pi);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
}
```

Call this at the very end of a Complete uninstall, just before the completion dialog's "Close" button triggers `wxExit()`.

---

## 7. Uninstall Completion Dialog

After uninstall finishes, replace progress UI with a completion message:

```
┌──────────────────────────────────────────────────┐
│  Uninstall Complete                              │
├──────────────────────────────────────────────────┤
│                                                  │
│  ✓ Disco Flight Assistant has been removed.      │
│                                                  │
│  [Note about preserved files if KeepUserData]    │
│  Your settings and custom checklists were        │
│  preserved at:                                   │
│  C:\Program Files\Disco Flight Assistant\config\ │
│                                                  │
│                            [Close]               │
└──────────────────────────────────────────────────┘
```
