# Phase 4 of 8 — wxWidgets GUI Wizard
## InstallerWizard · All Wizard Pages · Theme

**Requires Phase 2 (Core Engine) and Phase 3 (DCS Integration) to be complete first.**

---

## 1. Overview

The installer GUI is a `wxWizard`-based multi-page dialog. The engine runs in a **background worker thread** on the Progress page — the GUI thread must never block. All communication from worker thread to GUI uses `wxThreadEvent` with `CallAfter()`.

---

## 2. InstallerApp — Application Entry Point

**File:** `installer/InstallerApp.h/.cpp`

```cpp
class InstallerApp : public wxApp {
public:
    bool OnInit() override;
    int  OnExit() override;

private:
    // Owned by the app; passed into the wizard
    InstallerConfig  m_config;
    InstallLogger*   m_logger   = nullptr;
    RollbackManager* m_rollback = nullptr;
};

bool InstallerApp::OnInit() {
    // 1. Initialize COM (required for IShellLink, INetFwPolicy2)
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    // 2. Run SystemProbe synchronously before showing any UI
    //    If probe finds a fatal condition (not admin, wrong OS), show error and exit
    SystemProbe probe;
    if (!probe.Probe(m_config)) {
        wxMessageBox(L"System requirements not met.\nSee log for details.",
                     L"Disco Flight Assistant Installer",
                     wxOK | wxICON_ERROR);
        return false;
    }

    // 3. Create wizard and show it
    InstallerWizard* wizard = new InstallerWizard(nullptr, m_config, *m_logger, *m_rollback);
    wizard->RunWizard(wizard->GetFirstPage());
    wizard->Destroy();
    return false;  // Return false = no main window loop; wizard was the whole app
}
```

---

## 3. InstallerWizard Container

**File:** `installer/gui/InstallerWizard.h/.cpp`

```cpp
class InstallerWizard : public wxWizard {
public:
    InstallerWizard(wxWindow* parent, InstallerConfig& config,
                    InstallLogger& logger, RollbackManager& rollback);

    wxWizardPage* GetFirstPage() const;

private:
    // Page instances (owned by wizard)
    WelcomePage*     m_welcomePage;
    LicensePage*     m_licensePage;
    InstallDirPage*  m_installDirPage;
    DCSConfigPage*   m_dcsConfigPage;
    ComponentsPage*  m_componentsPage;
    SummaryPage*     m_summaryPage;
    ProgressPage*    m_progressPage;
    CompletionPage*  m_completionPage;

    InstallerConfig&  m_config;
    InstallLogger&    m_logger;
    RollbackManager&  m_rollback;

    void BuildPageChain();
    void OnWizardCancel(wxWizardEvent& evt);
    void OnPageChanging(wxWizardEvent& evt);
};
```

### 3.1 Page Chain

```
WelcomePage → LicensePage → InstallDirPage → DCSConfigPage
           → ComponentsPage → SummaryPage → ProgressPage → CompletionPage
```

The chain is set with `wxWizardPageSimple::Chain(page1, page2)`.

### 3.2 Cancel Handling

```cpp
void InstallerWizard::OnWizardCancel(wxWizardEvent& evt) {
    // If we're on ProgressPage and installation is in progress, ask the engine to cancel
    // and wait for it, then rollback
    // On any other page, just close
    int answer = wxMessageBox(
        L"Are you sure you want to cancel the installation?",
        L"Cancel Installation",
        wxYES_NO | wxICON_QUESTION);
    if (answer != wxYES) {
        evt.Veto();  // Don't actually cancel
        return;
    }
    // Allow cancel
}
```

---

## 4. InstallerTheme

**File:** `installer/gui/InstallerTheme.h/.cpp`

```cpp
// All visual constants in one place — easy to update for branding

namespace InstallerTheme {
    // Colors
    const wxColour BannerBackground  = wxColour(30, 40, 60);    // Dark navy
    const wxColour BannerText        = wxColour(255, 255, 255); // White
    const wxColour AccentColor       = wxColour(0, 120, 215);   // Windows blue
    const wxColour PageBackground    = wxColour(255, 255, 255);
    const wxColour SectionHeaderColor= wxColour(30, 40, 60);

    // Fonts
    wxFont TitleFont();      // Bold, 14pt
    wxFont SubtitleFont();   // Regular, 10pt
    wxFont BodyFont();       // Regular, 9pt

    // Sizes
    const wxSize  WizardSize    = wxSize(700, 500);
    const int     BannerHeight  = 60;
    const int     PagePadding   = 20;

    // Applies consistent background and font to any panel
    void ApplyPageStyle(wxPanel* panel);
    void ApplyBannerStyle(wxPanel* bannerPanel, wxStaticText* title, wxStaticText* subtitle);
}
```

---

## 5. Individual Page Implementations

### 5.1 WelcomePage

**Purpose:** First screen. Shows branding, brief description, warns if upgrade detected.

**Layout:**
```
┌─────────────────────────────────────────┐
│  [Sidebar image/gradient]               │
│  Welcome to Disco Flight Assistant      │
│  Setup                                  │
│                                         │
│  Version 1.0.0                          │
│                                         │
│  This wizard will install Disco Flight  │
│  Assistant on your computer.            │
│                                         │
│  [UPGRADE NOTICE BOX - shown if upgrade]│
│  An existing installation was found     │
│  (v0.9.0). This will upgrade it.        │
│                                         │
│  Click Next to continue or Cancel to    │
│  exit.                                  │
└─────────────────────────────────────────┘
```

**Key behaviors:**
- Show upgrade notice box (styled with yellow background) if `config.existingInstallFound`
- "Back" button disabled on this page
- No user input required

### 5.2 LicensePage

**Purpose:** Show license text. User must scroll and accept.

**Layout:**
```
┌─────────────────────────────────────────┐
│  License Agreement                      │
│  Please read the following license...   │
├─────────────────────────────────────────┤
│  ┌─────────────────────────────────┐    │
│  │ [wxTextCtrl - read only, scroll]│    │
│  │  License text here...           │    │
│  │                                 │    │
│  └─────────────────────────────────┘    │
│                                         │
│  ○ I accept the license agreement       │
│  ○ I do not accept                      │
└─────────────────────────────────────────┘
```

**Key behaviors:**
- "Next" button disabled until "I accept" radio is selected
- Bind `wxEVT_RADIOBUTTON` to enable/disable Next
- License text loaded from embedded resource or file at `docs/LICENSE.txt`

### 5.3 InstallDirPage

**Purpose:** Let user choose installation directory. Show disk space.

**Layout:**
```
┌─────────────────────────────────────────┐
│  Installation Location                  │
│  Choose where to install Disco...       │
├─────────────────────────────────────────┤
│                                         │
│  Destination Folder:                    │
│  ┌──────────────────────────┐  [Browse] │
│  │ C:\Program Files\Disco.. │           │
│  └──────────────────────────┘           │
│                                         │
│  Space required:   250 MB               │
│  Space available:  45.2 GB  ✓           │
│                                         │
│  [Warning label - hidden unless error]  │
│  ⚠ Selected path is inside DCS dir...   │
└─────────────────────────────────────────┘
```

**Key behaviors:**

```cpp
// Browse button opens wxDirDialog
void OnBrowse(wxCommandEvent&) {
    wxDirDialog dlg(this, L"Choose Installation Folder",
                    m_pathCtrl->GetValue(),
                    wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);
    if (dlg.ShowModal() == wxID_OK) {
        m_pathCtrl->SetValue(dlg.GetPath());
        ValidatePath(dlg.GetPath());
    }
}

// Path validation — called on every text change and on Next press
void ValidatePath(const wxString& path) {
    // 1. Check disk space on that drive
    // 2. Check write permissions
    // 3. Warn if inside DCS directory
    // 4. Enable/disable Next accordingly
    // 5. Update available space label
}
```

**Validation rules:**
- Path must not be empty
- Drive must have enough free space (`config.requiredDiskBytes`)
- Path must be writable (try `CreateFileW` for test file)
- If path is inside any DCS instance path, show warning (allow override, not block)
- If path contains a non-ASCII character, warn but allow

### 5.4 DCSConfigPage

**Purpose:** Show detected DCS installations; let user choose which to integrate with.

**Layout (single DCS found):**
```
┌─────────────────────────────────────────┐
│  DCS World Integration                  │
│  Configure how Disco connects to DCS    │
├─────────────────────────────────────────┤
│                                         │
│  Detected DCS Installations:            │
│  ┌─────────────────────────────────┐    │
│  │ ☑ DCS World                     │    │
│  │   C:\Program Files\Eagle Dyn... │    │
│  │   Saved Games: ...\DCS          │    │
│  │                                 │    │
│  │ ☐ DCS World OpenBeta            │    │
│  │   (Not detected)                │    │
│  └─────────────────────────────────┘    │
│                                         │
│  ☑ Enable DCS integration               │
│  ☐ Skip DCS integration                 │
│                                         │
│  Saved Games folder: [...........] [Browse] │
│  (override if auto-detection is wrong)  │
└─────────────────────────────────────────┘
```

**Layout (DCS not found):**
```
│  ⚠ No DCS World installation was detected.      │
│  You can still install Disco and configure       │
│  DCS integration manually later.                 │
│  Or specify your DCS Saved Games folder below:   │
│  [path entry] [Browse]                           │
```

**Key behaviors:**
- `wxCheckListBox` or a `wxScrolledWindow` with individual `wxCheckBox` per DCS instance
- If no DCS found, show warning text; "Skip DCS integration" auto-selected
- Saved Games path text field: pre-filled from detection; editable
- "Browse" for Saved Games folder uses `wxDirDialog`
- On page change, update `config.dcsInstances[i].selected`

### 5.5 ComponentsPage

**Purpose:** Optional component selection + shortcut preferences.

**Layout:**
```
┌─────────────────────────────────────────┐
│  Select Components                      │
├─────────────────────────────────────────┤
│  Components:                            │
│  ☑ Core Application        (required)   │
│  ☑ Voice Engine             (required)  │
│  ☑ Documentation                        │
│  ☐ Developer Tools                      │
│                                         │
│  Shortcuts:                             │
│  ☑ Create Desktop shortcut              │
│  ☑ Create Start Menu folder             │
│  ☐ Add to Quick Launch bar              │
│                                         │
│  Selected size: 248 MB                  │
└─────────────────────────────────────────┘
```

**Key behaviors:**
- Core and Voice Engine checkboxes are disabled (always checked)
- On any checkbox change, recalculate and display selected component size
- Save selections to `config.components` and `config.shortcuts`

### 5.6 SummaryPage

**Purpose:** Show a read-only summary before committing. Last chance to go Back.

**Layout:**
```
┌─────────────────────────────────────────┐
│  Ready to Install                       │
│  Review your selections before proceeding│
├─────────────────────────────────────────┤
│  Installation directory:                │
│    C:\Program Files\Disco Flight Asst   │
│                                         │
│  DCS Integration:                       │
│    ✓ DCS World  (C:\...\Saved Games\DCS)│
│                                         │
│  Components: Core, Voice, Documentation │
│  Shortcuts:  Desktop, Start Menu        │
│  Disk space: 248 MB required            │
│                                         │
│  Click Install to begin.                │
└─────────────────────────────────────────┘
```

**Key behaviors:**
- All text is generated dynamically from `config`
- "Next" button label changes to "Install" on this page
  ```cpp
  // In SummaryPage::OnPageShown():
  GetParent()->FindWindow(wxID_FORWARD)->SetLabel(L"Install");
  ```

### 5.7 ProgressPage

**Purpose:** Run installation in a worker thread; show live progress.

**Layout:**
```
┌─────────────────────────────────────────┐
│  Installing...                          │
├─────────────────────────────────────────┤
│                                         │
│  [████████████░░░░░░░░░░] 42%           │
│                                         │
│  Installing voice engine libraries...   │
│                                         │
│  ┌─────────────────────────────────┐    │
│  │ [Log output window - read only] │    │
│  │  Creating directory bin/        │    │
│  │  Copying DiscoFlightAsst.exe    │    │
│  │  ...                            │    │
│  └─────────────────────────────────┘    │
│                                         │
│  [Cancel]  (disabled after 90%)         │
└─────────────────────────────────────────┘
```

**Key behaviors:**

```cpp
class ProgressPage : public wxWizardPageSimple {
public:
    // Called when wizard navigates to this page
    void OnPageShown(wxShowEvent& evt);

private:
    wxGauge*    m_gauge;
    wxStaticText* m_statusText;
    wxTextCtrl* m_logOutput;    // Read-only, auto-scrolls
    wxButton*   m_cancelBtn;

    std::unique_ptr<InstallEngine> m_engine;
    std::thread m_workerThread;

    void StartInstallation();

    // Called from worker thread via CallAfter
    void OnProgress(int percent, const wxString& msg);
    void OnInstallComplete(bool success);
    void OnInstallFailed(const wxString& errorMsg);
};

void ProgressPage::StartInstallation() {
    // Disable Back and Next buttons
    GetParent()->FindWindow(wxID_BACKWARD)->Enable(false);
    GetParent()->FindWindow(wxID_FORWARD)->Enable(false);

    m_workerThread = std::thread([this]() {
        bool ok = true;
        ok = ok && m_engine->RunPreChecks();
        ok = ok && m_engine->RunBackup();
        ok = ok && m_engine->RunFileInstallation();
        ok = ok && m_engine->RunDCSIntegration();
        ok = ok && m_engine->RunSystemIntegration();
        ok = ok && m_engine->RunPostInstall();

        CallAfter([this, ok]() {
            if (ok) OnInstallComplete(true);
            else    OnInstallFailed(L"Installation failed. See log for details.");
        });
    });
    m_workerThread.detach();
}

// Called by engine's progress callback (from worker thread)
// MUST use CallAfter — never touch wx controls from non-GUI thread
m_engine->SetProgressCallback([this](int pct, const std::wstring& msg) {
    CallAfter([this, pct, msg]() {
        OnProgress(pct, wxString(msg));
    });
});
```

**Cancel during installation:**
```cpp
void ProgressPage::OnCancel(wxCommandEvent&) {
    m_cancelBtn->Enable(false);
    m_statusText->SetLabel(L"Cancelling...");
    m_engine->RequestCancel();
    // Worker thread detects cancel, returns false
    // OnInstallFailed is called → rollback runs → navigate back
}
```

### 5.8 CompletionPage

**Purpose:** Show success or failure. Offer to launch app.

**Layout (success):**
```
┌─────────────────────────────────────────┐
│  [Sidebar image]                        │
│  Installation Complete!                 │
│                                         │
│  Disco Flight Assistant has been        │
│  successfully installed.                │
│                                         │
│  Installation path:                     │
│    C:\Program Files\Disco Flight Asst   │
│                                         │
│  DCS Integration: Configured ✓          │
│                                         │
│  ☑ Launch Disco Flight Assistant        │
│  ☐ View installation log                │
│  ☐ Open documentation                   │
└─────────────────────────────────────────┘
```

**Layout (failure):**
```
│  Installation Failed                            │
│  An error occurred. Any changes have been       │
│  rolled back.                                   │
│  Error: [message]                               │
│  [View Log]  [Close]                            │
```

**Key behaviors:**
- On Finish: if "Launch" checkbox checked, call `wxExecute(exePath)`
- On Finish: if "View log" checked, call `ShellExecuteW` to open log file
- "Back" and "Next/Finish" buttons: only "Finish" enabled
- "Finish" button label set via `GetParent()->SetLabel(wxID_FORWARD, L"Finish")`

---

## 6. Page Navigation Guard

Some pages must validate before allowing Next. Use `wxEVT_WIZARD_PAGE_CHANGING`:

```cpp
// In InstallerWizard constructor:
Bind(wxEVT_WIZARD_PAGE_CHANGING, &InstallerWizard::OnPageChanging, this);

void InstallerWizard::OnPageChanging(wxWizardEvent& evt) {
    if (!evt.GetDirection()) return;  // Going Back — always allow

    wxWizardPage* current = evt.GetPage();

    if (current == m_installDirPage) {
        if (!m_installDirPage->ValidateAndSave()) {
            evt.Veto();
        }
    }
    else if (current == m_dcsConfigPage) {
        m_dcsConfigPage->SaveSelections();
    }
    else if (current == m_componentsPage) {
        m_componentsPage->SaveSelections();
    }
}
```

---

## 7. wxWidgets Build Requirements for GUI

Ensure these wxWidgets components are linked:
- `wxcore` — windows, controls, events
- `wxbase` — strings, file I/O
- `wxadv` — `wxWizard` lives here

CMake usage:
```cmake
find_package(wxWidgets REQUIRED COMPONENTS adv core base)
include(${wxWidgets_USE_FILE})
target_link_libraries(DiscoInstaller PRIVATE ${wxWidgets_LIBRARIES})
```
