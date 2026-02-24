# Project Disco — wxWidgets UI Implementation Plan
## Replacing Phase 4 (Nuklear) with wxWidgets

**Version:** 1.0  
**Date:** February 2026  
**Status:** Approved Replacement for Nuklear Phase 4  
**Scope:** Drop-in replacement for the Nuklear UI described in Disco_Implementation_Plan_Part2.md Phase 4

---

## Why wxWidgets Over Nuklear

Nuklear is an immediate-mode GUI that requires a rendering backend (SDL2 or Win32 GDI) and manual layout management. It becomes difficult to maintain when widgets grow in complexity (e.g., animated indicators, styled list views, combo boxes with live data). wxWidgets is a retained-mode, native-looking framework that compiles to Win32 controls on Windows, gives you proper dialog management, real scrolling text controls, and proper comboboxes — all without writing a rendering loop. The threading model also maps cleanly onto the existing `UIEventQueue` architecture already planned for the project.

**Functional parity is 100%.** Every widget described in the Nuklear plan has a direct wxWidgets equivalent, and most are easier to implement.

---

## Section 1 — Prerequisites & Build Integration

### 1.1 Obtaining wxWidgets

Download the **wxWidgets 3.2.x** source from https://www.wxwidgets.org/downloads/. Use the Windows installer or clone the repo. The minimum required version is 3.2.0 for full C++17 support.

**Directory convention for this project:**
```
third_party/
  wxWidgets/        ← full wxWidgets source tree
```

Do not use a pre-built binary distribution. Building from source ensures the runtime links statically, which is required for a no-dependency installer.

### 1.2 Building wxWidgets (Static, Unicode, Release + Debug)

Open `third_party/wxWidgets/build/msw/wx_vc17.sln` in Visual Studio 2022. Build the following configurations:

| Configuration | Use |
|---|---|
| `Debug DLL` | Not needed — skip |
| `Release DLL` | Not needed — skip |
| `Debug` (static) | Dev builds |
| `Release` (static) | Installer build |

Set these project properties before building:
- **Character Set:** Unicode (already default in 3.2)
- **Runtime Library:** `/MT` (Release), `/MTd` (Debug) — matches the rest of Disco
- **Preprocessor:** Add `wxUSE_STL=1` to align string handling with `std::string`

After the build completes, two sets of `.lib` files will be in `third_party/wxWidgets/lib/vc_x64_lib/`.

### 1.3 CMake Integration

Add the following to your root `CMakeLists.txt`. This replaces the Nuklear and SDL2 entries entirely.

```cmake
# --- wxWidgets ---
set(wxWidgets_ROOT_DIR "${CMAKE_SOURCE_DIR}/third_party/wxWidgets")
set(wxWidgets_LIB_DIR  "${wxWidgets_ROOT_DIR}/lib/vc_x64_lib")
set(wxWidgets_CONFIGURATION mswu)   # unicode, static

find_package(wxWidgets REQUIRED
    COMPONENTS core base)

include(${wxWidgets_USE_FILE})

target_link_libraries(Disco PRIVATE ${wxWidgets_LIBRARIES})
target_include_directories(Disco PRIVATE ${wxWidgets_INCLUDE_DIRS})

# wxWidgets on Win32 requires these system libs
target_link_libraries(Disco PRIVATE
    comctl32 rpcrt4 winmm ole32 oleaut32 uuid)
```

Because wxWidgets uses its own `WinMain` entry point via `wxIMPLEMENT_APP`, you must also change the linker subsystem:

```cmake
set_target_properties(Disco PROPERTIES
    WIN32_EXECUTABLE TRUE)   # /SUBSYSTEM:WINDOWS, not CONSOLE
```

For debug builds, keep a console window for log output by adding:
```cmake
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set_target_properties(Disco PROPERTIES WIN32_EXECUTABLE FALSE)
endif()
```

### 1.4 Removing Nuklear from the Build

Delete or comment out any references to:
- `nuklear.h` includes
- SDL2 find_package calls  
- Win32 GDI rendering backend files
- The `nk_context*` pointer in `Application`

The audio pipeline, `VoiceManager`, `SequenceRunner`, `ChecklistManager`, and `DCSBIOSInterface` are **untouched**. Only the rendering layer changes.

---

## Section 2 — Application Entry Point

### 2.1 wxApp Subclass

wxWidgets requires a subclass of `wxApp` as the application entry point. This replaces your existing `main()` or `WinMain()`.

**File:** `src/ui/DiscoApp.h`
```cpp
#pragma once
#include <wx/wx.h>

class DiscoApp : public wxApp {
public:
    bool OnInit() override;
    int  OnExit() override;
};

wxDECLARE_APP(DiscoApp);
```

**File:** `src/ui/DiscoApp.cpp`
```cpp
#include "DiscoApp.h"
#include "MainFrame.h"
#include "../core/Application.h"   // your existing app core

wxIMPLEMENT_APP(DiscoApp);

bool DiscoApp::OnInit() {
    // Initialize your core systems (VoiceManager, DCS-BIOS, etc.)
    // These are the same calls that previously lived in main().
    Application::Get().Initialize();

    MainFrame* frame = new MainFrame("Disco", wxDefaultPosition, wxSize(480, 580));
    frame->Show(true);
    return true;
}

int DiscoApp::OnExit() {
    Application::Get().Shutdown();
    return 0;
}
```

> **Threading note:** `OnInit()` runs on the main thread. Do NOT start the `VoiceManager` audio capture thread here if it will call back into wxWidgets — see Section 3 (thread safety) first.

---

## Section 3 — Thread Safety Architecture

This is the most critical section. The rules are identical to the Nuklear plan: **the UI must never be called from a background thread**. wxWidgets enforces this strictly — calling any `wxWindow` method from a non-main thread will crash or produce undefined behavior.

### 3.1 UIEventQueue (Carry Over From Nuklear Plan)

The `UIEventQueue` class already planned for the Nuklear implementation is reused without modification. It is a thread-safe SPSC or mutex-protected queue of `UIEvent` structs that `VoiceManager`, `SequenceRunner`, and `ChecklistManager` push events onto.

```cpp
// Already defined in your plan — no changes needed
struct UIEvent {
    enum class Type {
        TranscriptLine,
        StatusUpdate,
        ChecklistStateChange,
        BiosDebugLine,
        IntentTrace,
        LatencyUpdate
    };
    Type type;
    std::string payload;
    // ... additional fields per type
};
```

### 3.2 wxTimer Drain Loop

Instead of Nuklear's `ProcessUiEventQueue()` call inside the render loop, wxWidgets uses a `wxTimer` to drain the queue on the main thread at a regular interval.

```cpp
// In MainFrame constructor:
m_updateTimer = new wxTimer(this, ID_UPDATE_TIMER);
m_updateTimer->Start(33);  // ~30fps drain rate

// Event table entry:
EVT_TIMER(ID_UPDATE_TIMER, MainFrame::OnUpdateTimer)

// Handler:
void MainFrame::OnUpdateTimer(wxTimerEvent&) {
    UIEvent ev;
    while (g_uiEventQueue.TryPop(ev)) {
        DispatchUIEvent(ev);
    }
}
```

This achieves the same non-blocking drain behavior as the Nuklear plan's `ProcessUiEventQueue()`, and is completely thread-safe because the timer fires on the main thread.

### 3.3 wxPostEvent Alternative (for Urgent Events)

For time-sensitive updates (e.g., immediately showing a transcript line the moment it is recognized), background threads can call `wxPostEvent()` with a custom `wxCommandEvent`. This is wxWidgets' documented cross-thread messaging mechanism and is safe from any thread.

```cpp
// From VoiceManager worker thread:
wxCommandEvent* evt = new wxCommandEvent(EVT_TRANSCRIPT_UPDATE);
evt->SetString(wxString::FromUTF8(line));
wxPostEvent(mainFramePtr, *evt);
delete evt; // wxPostEvent copies
```

Use the timer drain for non-urgent updates (BIOS debug stream, latency stats) and `wxPostEvent` for user-visible transcript lines and checklist state changes.

---

## Section 4 — MainFrame & Window Layout

### 4.1 MainFrame Class

**File:** `src/ui/MainFrame.h`

```cpp
#pragma once
#include <wx/wx.h>
#include <wx/notebook.h>
#include <wx/timer.h>

class MonitorPanel;
class ChecklistPanel;
class ConfigPanel;
class DebugPanel;

class MainFrame : public wxFrame {
public:
    MainFrame(const wxString& title, const wxPoint& pos, const wxSize& size);
    ~MainFrame();

private:
    // Sub-panels (one per tab)
    MonitorPanel*   m_monitorPanel   = nullptr;
    ChecklistPanel* m_checklistPanel = nullptr;
    ConfigPanel*    m_configPanel    = nullptr;
    DebugPanel*     m_debugPanel     = nullptr;

    wxNotebook* m_notebook = nullptr;
    wxTimer*    m_updateTimer = nullptr;

    void OnClose(wxCloseEvent& evt);
    void OnUpdateTimer(wxTimerEvent& evt);
    void DispatchUIEvent(const UIEvent& ev);

    wxDECLARE_EVENT_TABLE();
};
```

### 4.2 Window Flags

Set these in the `MainFrame` constructor call to `wxFrame`:

```cpp
MainFrame::MainFrame(...)
    : wxFrame(nullptr, wxID_ANY, title, pos, size,
              wxDEFAULT_FRAME_STYLE | wxSTAY_ON_TOP)
```

`wxSTAY_ON_TOP` replaces the always-on-top behavior from the Nuklear plan. This uses the native Win32 `HWND_TOPMOST` flag.

Set a minimum size to prevent the window from being collapsed to unusable dimensions:
```cpp
SetMinSize(wxSize(400, 500));
```

### 4.3 wxNotebook (Tab Control)

```cpp
m_notebook = new wxNotebook(this, wxID_ANY);

m_monitorPanel   = new MonitorPanel(m_notebook);
m_checklistPanel = new ChecklistPanel(m_notebook);
m_configPanel    = new ConfigPanel(m_notebook);
m_debugPanel     = new DebugPanel(m_notebook);

m_notebook->AddPage(m_monitorPanel,   "Monitor",   true);   // default tab
m_notebook->AddPage(m_checklistPanel, "Checklist", false);
m_notebook->AddPage(m_configPanel,    "Config",    false);
m_notebook->AddPage(m_debugPanel,     "Debug",     false);

wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
sizer->Add(m_notebook, 1, wxEXPAND);
SetSizer(sizer);
```

### 4.4 Application Icon

Set the window icon using a bundled `.ico` resource:

```cpp
SetIcon(wxIcon("IDI_DISCO", wxBITMAP_TYPE_ICO_RESOURCE));
```

Add the icon to your `.rc` file:
```
IDI_DISCO ICON "resources/disco.ico"
```

---

## Section 5 — Tab 1: Monitor Panel

**File:** `src/ui/MonitorPanel.h` / `MonitorPanel.cpp`

The Monitor tab is the home screen. It provides at-a-glance status and the conversation transcript.

### 5.1 Layout

```
┌──────────────────────────────────────┐
│  [Aircraft Name — large, colored]    │  ← wxStaticText, font size 14 bold
├──────────────────────────────────────┤
│  ● DCS    ● Mic    ● TTS             │  ← Custom status dots (see 5.2)
│  [VOICE ACTIVE] badge                │  ← wxStaticText, colored background
├──────────────────────────────────────┤
│  [Listening indicator / pulse anim]  │  ← wxPanel with OnPaint override
├──────────────────────────────────────┤
│  Transcript (scrollable)             │
│  [You] Gear down                     │  ← wxTextCtrl, multiline, read-only
│  [Disco] Gear is down, confirmed.    │
│  ...                                 │
└──────────────────────────────────────┘
```

### 5.2 Aircraft Name Display

```cpp
m_aircraftLabel = new wxStaticText(this, wxID_ANY, "Searching for DCS...",
    wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
wxFont boldFont = m_aircraftLabel->GetFont();
boldFont.SetPointSize(14);
boldFont.SetWeight(wxFONTWEIGHT_BOLD);
m_aircraftLabel->SetFont(boldFont);
```

Color states (called from `UpdateAircraftState()`):
- **Connected:** `SetForegroundColour(wxColour(0, 200, 0))`
- **Searching:** `SetForegroundColour(wxColour(255, 180, 0))`
- **Disconnected:** `SetForegroundColour(wxColour(200, 0, 0))`

### 5.3 Status Indicator Dots

wxWidgets does not have a native circular indicator widget. Implement a small `StatusDot` custom `wxPanel` subclass:

```cpp
class StatusDot : public wxPanel {
public:
    StatusDot(wxWindow* parent, const wxString& label);
    void SetState(bool active);

private:
    bool m_active = false;
    wxString m_label;
    void OnPaint(wxPaintEvent&);
};

void StatusDot::OnPaint(wxPaintEvent&) {
    wxPaintDC dc(this);
    wxColour col = m_active ? wxColour(0, 200, 0) : wxColour(200, 0, 0);
    dc.SetBrush(wxBrush(col));
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.DrawCircle(8, 8, 7);
    dc.DrawText(m_label, 20, 0);
}
```

Create three of these for DCS, Mic, and TTS. Arrange them in a horizontal `wxBoxSizer`.

### 5.4 Listening Indicator (Animated Pulse)

Create a custom `wxPanel` subclass `MicIndicator` that pulses its opacity when listening is active.

```cpp
class MicIndicator : public wxPanel {
public:
    MicIndicator(wxWindow* parent);
    void SetListening(bool active);

private:
    bool    m_listening = false;
    float   m_phase     = 0.0f;
    wxTimer m_animTimer;
    void OnPaint(wxPaintEvent&);
    void OnAnimTimer(wxTimerEvent&);
};

void MicIndicator::OnAnimTimer(wxTimerEvent&) {
    if (!m_listening) return;
    m_phase += 0.1f;
    if (m_phase > 6.28f) m_phase = 0.0f;
    Refresh();   // triggers OnPaint
}

void MicIndicator::OnPaint(wxPaintEvent&) {
    wxPaintDC dc(this);
    if (!m_listening) {
        // Draw grey mic icon or flat circle
        return;
    }
    float alpha = 0.4f + 0.6f * (0.5f + 0.5f * sinf(m_phase));
    uint8_t a = (uint8_t)(alpha * 255);
    dc.SetBrush(wxBrush(wxColour(0, 180, 255, a)));
    dc.SetPen(*wxTRANSPARENT_PEN);
    wxSize sz = GetSize();
    dc.DrawCircle(sz.x / 2, sz.y / 2, 12);
}
```

Start `m_animTimer` at 33ms when `SetListening(true)` is called; stop it when false.

> **Note:** wxWidgets alpha blending in `wxPaintDC` requires `wxGCDC` (Graphics Context DC) for proper alpha support on Windows. Replace `wxPaintDC` with:
> ```cpp
> wxAutoBufferedPaintDC dc(this);
> wxGCDC gcdc(dc);
> ```

### 5.5 Transcript Log

```cpp
m_transcript = new wxTextCtrl(this, wxID_ANY, "",
    wxDefaultPosition, wxDefaultSize,
    wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 | wxHSCROLL);

wxFont monoFont(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
m_transcript->SetFont(monoFont);
m_transcript->SetBackgroundColour(wxColour(20, 20, 20));
m_transcript->SetForegroundColour(wxColour(200, 200, 200));
```

To append a line and auto-scroll:

```cpp
void MonitorPanel::AppendTranscript(const wxString& line, TranscriptSide side) {
    wxTextAttr attr;
    if (side == TranscriptSide::User)
        attr.SetTextColour(wxColour(180, 220, 255));   // light blue for pilot
    else
        attr.SetTextColour(wxColour(200, 255, 180));   // light green for Disco

    m_transcript->SetDefaultStyle(attr);
    m_transcript->AppendText(line + "\n");

    // Auto-scroll to bottom
    m_transcript->ShowPosition(m_transcript->GetLastPosition());
}
```

Limit the transcript to 200 lines to prevent unbounded memory growth. Before appending, check `m_transcript->GetNumberOfLines()` and call `m_transcript->Remove(0, lineEnd)` to trim the top when over limit.

### 5.6 Mode Badge

```cpp
m_modeBadge = new wxStaticText(this, wxID_ANY, "PTT MODE",
    wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL | wxBORDER_SIMPLE);
m_modeBadge->SetBackgroundColour(wxColour(60, 60, 60));
m_modeBadge->SetForegroundColour(wxColour(255, 220, 50));
```

Update via `UpdateModeBadge(const wxString& mode)` called from `DispatchUIEvent`.

---

## Section 6 — Tab 2: Checklist Panel

**File:** `src/ui/ChecklistPanel.h` / `ChecklistPanel.cpp`

### 6.1 Idle State

When no checklist is active, show centered instructional text:

```cpp
m_idleLabel = new wxStaticText(this, wxID_ANY,
    "No checklist running.\nSay: 'Run landing checklist'",
    wxDefaultPosition, wxDefaultSize,
    wxALIGN_CENTRE_HORIZONTAL);
```

### 6.2 Active Checklist Display

When a checklist starts, hide `m_idleLabel` and show:

1. **Checklist name** — `wxStaticText`, bold, centered
2. **Item list** — `wxScrolledWindow` containing a vertical `wxBoxSizer` of item rows
3. **Abort button** — `wxButton` that fires an abort voice command via the `UIEventQueue` in reverse (a UI→VoiceManager command queue)

Each checklist item row contains:
- `wxCheckBox` — checked when item is complete, disabled (read-only state, use `Enable(false)` after checking)
- `wxStaticText` — the challenge text

```cpp
void ChecklistPanel::LoadChecklist(const ChecklistUIState& state) {
    m_itemSizer->Clear(true);   // delete all child windows

    m_checklistName->SetLabel(wxString::FromUTF8(state.name));

    for (int i = 0; i < (int)state.items.size(); ++i) {
        wxBoxSizer* row = new wxBoxSizer(wxHORIZONTAL);
        wxCheckBox* cb = new wxCheckBox(m_scrollPanel, wxID_ANY, "");
        cb->SetValue(i < state.currentIndex);
        cb->Enable(false);   // Read-only — driven by voice, not mouse

        wxStaticText* lbl = new wxStaticText(m_scrollPanel, wxID_ANY,
            wxString::FromUTF8(state.items[i].challenge));

        // Highlight active item
        if (i == state.currentIndex) {
            lbl->SetForegroundColour(wxColour(255, 220, 50));
            wxFont f = lbl->GetFont();
            f.SetWeight(wxFONTWEIGHT_BOLD);
            lbl->SetFont(f);
        }

        row->Add(cb,  0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 8);
        row->Add(lbl, 1, wxALIGN_CENTRE_VERTICAL);
        m_itemSizer->Add(row, 0, wxEXPAND | wxBOTTOM, 4);
    }

    m_scrollPanel->FitInside();
    m_scrollPanel->Layout();
}
```

Call `LoadChecklist()` whenever a `UIEvent::ChecklistStateChange` is received.

Scroll the active item into view after loading:
```cpp
// Scroll to keep active item visible
m_scrollPanel->Scroll(0, state.currentIndex * 30);  // 30px per row approx
```

---

## Section 7 — Tab 3: Config Panel

**File:** `src/ui/ConfigPanel.h` / `ConfigPanel.cpp`

### 7.1 Layout

Use a `wxFlexGridSizer(2, 2, 8, 16)` — two columns (label + control), 8px row gap, 16px column gap. This produces a clean aligned form.

```
Label              Control
-----------        --------------------------
Microphone:        [ComboBox ▼]
Voice Model:       [ComboBox ▼]
Input Mode:        ○ Always Listening  ○ PTT
PTT Key:           [F1        ] [Bind...]
TTS Volume:        [━━━━●──────────] 70%
Banter Volume:     [━━━━━━━●────────] 85%
Banter:            [✓] Enable banter
                   [Save Settings]
```

### 7.2 Microphone ComboBox

```cpp
m_micCombo = new wxComboBox(this, wxID_ANY, "", wxDefaultPosition,
    wxDefaultSize, 0, nullptr, wxCB_READONLY);

// Populate from miniaudio enumeration (called once at startup)
void ConfigPanel::PopulateMicDevices(const std::vector<std::string>& devices) {
    m_micCombo->Clear();
    for (auto& d : devices)
        m_micCombo->Append(wxString::FromUTF8(d));
    // Select currently active device
    m_micCombo->SetSelection(0);
}
```

Bind the `wxEVT_COMBOBOX` event to call `VoiceManager::ChangeMicDevice()` via the command queue (do not call directly from the UI thread if VoiceManager is on another thread).

### 7.3 Voice Model ComboBox

```cpp
m_modelCombo = new wxComboBox(this, wxID_ANY, "", wxDefaultPosition,
    wxDefaultSize, 0, nullptr, wxCB_READONLY);

// Scan models/tts/ directory for .onnx files
void ConfigPanel::PopulateVoiceModels() {
    m_modelCombo->Clear();
    wxDir dir("models/tts");
    wxString filename;
    bool found = dir.GetFirst(&filename, "*.onnx", wxDIR_FILES);
    while (found) {
        m_modelCombo->Append(filename);
        found = dir.GetNext(&filename);
    }
}
```

### 7.4 Input Mode Radio Group

```cpp
wxString choices[] = { "Always Listening", "Push to Talk" };
m_inputModeRadio = new wxRadioBox(this, wxID_ANY, "Input Mode",
    wxDefaultPosition, wxDefaultSize,
    2, choices, 1, wxRA_SPECIFY_COLS);
```

### 7.5 PTT Key Binding

```cpp
m_pttDisplay = new wxTextCtrl(this, wxID_ANY, "F1",
    wxDefaultPosition, wxDefaultSize, wxTE_READONLY);

m_pttBindBtn = new wxButton(this, ID_BTN_BIND_PTT, "Bind...");

// Binding mode: show a modal dialog that captures the next keypress
void ConfigPanel::OnBindPTT(wxCommandEvent&) {
    KeyCaptureDialog dlg(this);
    if (dlg.ShowModal() == wxID_OK) {
        m_pttDisplay->SetValue(dlg.GetKeyName());
        m_pendingConfig.pttKey = dlg.GetKeyCode();
    }
}
```

**`KeyCaptureDialog`** is a small `wxDialog` with a single label ("Press any key...") that overrides `OnKeyDown` and stores the key code, then calls `EndModal(wxID_OK)`.

### 7.6 Volume Sliders

```cpp
// TTS volume: 0..100
m_ttsVolumeSlider = new wxSlider(this, wxID_ANY, 70, 0, 100,
    wxDefaultPosition, wxDefaultSize, wxSL_HORIZONTAL | wxSL_LABELS);

// Banter volume: 0..100
m_banterVolumeSlider = new wxSlider(this, wxID_ANY, 85, 0, 100,
    wxDefaultPosition, wxDefaultSize, wxSL_HORIZONTAL | wxSL_LABELS);
```

`wxSL_LABELS` draws min/max values automatically. Bind `wxEVT_SLIDER` to update an in-memory config struct in real time. Do not write to JSON on every slider move.

### 7.7 Banter Toggle

```cpp
m_banterCheckbox = new wxCheckBox(this, wxID_ANY, "Enable Banter");
m_banterCheckbox->SetValue(true);
```

### 7.8 Save Button & Config Persistence

```cpp
wxButton* saveBtn = new wxButton(this, ID_BTN_SAVE_CONFIG, "Save Settings");
Bind(wxEVT_BUTTON, &ConfigPanel::OnSave, this, ID_BTN_SAVE_CONFIG);

void ConfigPanel::OnSave(wxCommandEvent&) {
    // Write current widget state to m_config struct
    m_config.micDevice     = m_micCombo->GetStringSelection().ToStdString();
    m_config.voiceModel    = m_modelCombo->GetStringSelection().ToStdString();
    m_config.alwaysOn      = (m_inputModeRadio->GetSelection() == 0);
    m_config.pttKey        = m_pendingConfig.pttKey;
    m_config.ttsVolume     = m_ttsVolumeSlider->GetValue() / 100.0f;
    m_config.banterVolume  = m_banterVolumeSlider->GetValue() / 100.0f;
    m_config.banterEnabled = m_banterCheckbox->GetValue();

    ConfigManager::Get().Save(m_config, "disco_config.json");
    
    // Visual feedback
    wxMessageBox("Settings saved.", "Disco", wxOK | wxICON_INFORMATION, this);
}
```

Load config from JSON on `ConfigPanel` construction and populate all widgets from the loaded values before `Show()` is called.

---

## Section 8 — Tab 4: Debug Panel

**File:** `src/ui/DebugPanel.h` / `DebugPanel.cpp`

The Debug tab is for development and support. It should be hidden from normal users by checking for a `--debug` command-line flag in `DiscoApp::OnInit()`.

### 8.1 Visibility Control

```cpp
// In DiscoApp::OnInit():
bool showDebug = false;
for (int i = 1; i < argc; ++i)
    if (wxString(argv[i]) == "--debug") showDebug = true;

if (!showDebug)
    m_notebook->RemovePage(3);   // Remove Debug tab in release mode
```

### 8.2 BIOS Raw Stream

```cpp
m_biosStream = new wxTextCtrl(this, wxID_ANY, "",
    wxDefaultPosition, wxSize(-1, 150),
    wxTE_MULTILINE | wxTE_READONLY | wxHSCROLL);
```

Populated by `UIEvent::BiosDebugLine` events. Limit to 50 lines (trim from top when over limit — same technique as transcript).

### 8.3 ASR Confidence Display

```cpp
m_asrText  = new wxStaticText(this, wxID_ANY, "Recognized: —");
m_asrScore = new wxGauge(this, wxID_ANY, 100);   // progress bar 0-100%
m_asrConf  = new wxStaticText(this, wxID_ANY, "Confidence: —");
```

Update from `UIEvent::IntentTrace` payloads. The `wxGauge` gives a visual confidence bar without custom drawing.

### 8.4 Intent Resolution Trace

```cpp
m_intentTrace = new wxTextCtrl(this, wxID_ANY, "",
    wxDefaultPosition, wxSize(-1, 80),
    wxTE_MULTILINE | wxTE_READONLY);
```

Each `UIEvent::IntentTrace` appends a formatted line:
```
Heard: gear down → Normalized: gear down → Matched: GEAR_DOWN_CMD → BIOS: GEAR_LEVER=0
```

### 8.5 Manual Command Entry

```cpp
m_cmdEntry  = new wxTextCtrl(this, ID_CMD_ENTRY, "",
    wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
wxButton* sendBtn = new wxButton(this, ID_BTN_SEND_CMD, "Send");

// Bind both Enter key in the text ctrl and the button
Bind(wxEVT_TEXT_ENTER, &DebugPanel::OnSendCommand, this, ID_CMD_ENTRY);
Bind(wxEVT_BUTTON,     &DebugPanel::OnSendCommand, this, ID_BTN_SEND_CMD);

void DebugPanel::OnSendCommand(wxCommandEvent&) {
    wxString cmd = m_cmdEntry->GetValue().Trim();
    if (cmd.IsEmpty()) return;
    // Push command into the intent pipeline as if it came from ASR
    Application::Get().GetConversationManager().InjectCommand(cmd.ToStdString());
    m_cmdEntry->Clear();
}
```

### 8.6 Latency Display

```cpp
m_latencyLabel = new wxStaticText(this, wxID_ANY, "Avg Latency: — ms");
```

Updated from `UIEvent::LatencyUpdate`. Show a rolling 10-sample average. Color red if latency exceeds 500ms.

---

## Section 9 — UIEventQueue Dispatch (MainFrame Integration)

The `DispatchUIEvent()` function in `MainFrame` routes incoming events to the correct panel:

```cpp
void MainFrame::DispatchUIEvent(const UIEvent& ev) {
    switch (ev.type) {
    case UIEvent::Type::TranscriptLine:
        m_monitorPanel->AppendTranscript(
            wxString::FromUTF8(ev.payload),
            ev.side == UIEvent::Side::User
                ? MonitorPanel::TranscriptSide::User
                : MonitorPanel::TranscriptSide::Disco);
        break;

    case UIEvent::Type::StatusUpdate: {
        auto& s = ev.status;
        m_monitorPanel->UpdateDCSStatus(s.dcsConnected);
        m_monitorPanel->UpdateMicStatus(s.micActive);
        m_monitorPanel->UpdateTTSStatus(s.ttsReady);
        m_monitorPanel->UpdateAircraft(wxString::FromUTF8(s.aircraftName));
        m_monitorPanel->UpdateModeBadge(wxString::FromUTF8(s.modeName));
        m_monitorPanel->SetListening(s.listening);
        break;
    }

    case UIEvent::Type::ChecklistStateChange:
        m_checklistPanel->LoadChecklist(ev.checklistState);
        break;

    case UIEvent::Type::BiosDebugLine:
        m_debugPanel->AppendBiosLine(wxString::FromUTF8(ev.payload));
        break;

    case UIEvent::Type::IntentTrace:
        m_debugPanel->UpdateIntentTrace(ev.intentTrace);
        break;

    case UIEvent::Type::LatencyUpdate:
        m_debugPanel->UpdateLatency(ev.latencyMs);
        break;
    }
}
```

---

## Section 10 — Theming & Visual Style

Nuklear required explicit color definition for everything. wxWidgets defaults to the native OS theme, which looks professional but may conflict with a dark "tactical" aesthetic. Two options:

### Option A: Native Theme (Recommended for v1)

Accept the Windows native look. It integrates seamlessly with the OS and requires zero extra work. Pilots will recognize the familiar UI patterns.

Set window background only:
```cpp
SetBackgroundColour(wxColour(30, 30, 35));
```

For widgets that support custom colors (transcript, BIOS stream), apply dark colors as shown in each section above.

### Option B: Full Dark Theme

Use a third-party wxWidgets dark theme library such as **wxDarkMode** (header-only, available on GitHub) or implement `wxSystemAppearance` detection (available in wx 3.1.3+):

```cpp
if (wxSystemSettings::GetAppearance().IsDark()) {
    // Apply dark overrides
}
```

**Recommendation:** Implement Option A for the initial release. Save full dark theme as a v1.1 enhancement. The functional requirements (tabs, transcript, checklist, config) are identical regardless of theme.

---

## Section 11 — CMake Source File List

Add the following source files to your `CMakeLists.txt` target:

```cmake
target_sources(Disco PRIVATE
    src/ui/DiscoApp.cpp
    src/ui/MainFrame.cpp
    src/ui/MonitorPanel.cpp
    src/ui/ChecklistPanel.cpp
    src/ui/ConfigPanel.cpp
    src/ui/DebugPanel.cpp
    src/ui/StatusDot.cpp
    src/ui/MicIndicator.cpp
    src/ui/KeyCaptureDialog.cpp
    resources/disco.rc
)
```

---

## Section 12 — Phase 4 Revised Task Table

This table maps directly to the original Nuklear task table, replacing each task with its wxWidgets equivalent. Estimates are similar; some tasks are slightly faster due to wxWidgets' richer widget set.

| # | Task | Est. Time | Priority |
|---|------|-----------|----------|
| 1 | Add wxWidgets to CMake; verify empty window builds and links | 2 hrs | Critical |
| 2 | Implement `DiscoApp`, `MainFrame`, 4-tab `wxNotebook`, always-on-top | 1 hr | Critical |
| 3 | Implement `MonitorPanel`: aircraft label, `StatusDot` widgets, mode badge | 2 hrs | Critical |
| 4 | Implement `MicIndicator` with sine-wave pulse animation via `wxTimer` | 1 hr | High |
| 5 | Implement transcript `wxTextCtrl` with color-coded [You]/[Disco] lines and auto-scroll | 1.5 hrs | Critical |
| 6 | Implement `UIEventQueue` timer drain (30fps `wxTimer` in `MainFrame`) | 1 hr | Critical |
| 7 | Wire `VoiceManager` → `UIEventQueue` → `MonitorPanel` transcript updates | 45 min | High |
| 8 | Implement `ChecklistPanel`: idle state, `wxScrolledWindow` item list, highlight logic | 2 hrs | High |
| 9 | Wire `ChecklistManager` state changes → `UIEventQueue` → `ChecklistPanel` | 45 min | High |
| 10 | Implement `ConfigPanel`: mic combo, model combo, radio group, sliders, checkbox | 2.5 hrs | High |
| 11 | Implement `KeyCaptureDialog` for PTT key binding | 1 hr | High |
| 12 | Implement config load/save from `disco_config.json` via `ConfigManager` | 1 hr | High |
| 13 | Implement `DebugPanel`: BIOS stream, confidence gauge, intent trace, manual entry, latency | 2 hrs | Medium |
| 14 | Add `--debug` flag check; remove Debug tab in release builds | 30 min | Medium |
| 15 | Stress test: UI stays responsive during simulated heavy ASR activity | 30 min | Critical |
| 16 | Test: config values persist after full application close and reopen | 20 min | High |

**Total estimated time: ~20 hours** (same order of magnitude as Nuklear estimate of ~17 hours, with more robust output)

---

## Section 13 — Phase 4 Complete Criteria

These are identical to the original Nuklear completion criteria:

- ✅ All 4 tabs render without visual artifacts on Windows 10 and Windows 11
- ✅ UI never freezes during active voice processing (validated by stress test in task 15)
- ✅ Transcript updates arrive within one drain cycle (~33ms) of the voice event
- ✅ Checklist visual state matches audio state exactly at all times
- ✅ Config settings survive a full application close and reopen
- ✅ Status dots correctly reflect live DCS connection state (disconnect DCS → red dot within 1 second)
- ✅ `--debug` flag reveals the Debug tab; absent flag hides it
- ✅ Window remains always-on-top over DCS World in windowed mode

---

## Appendix A — wxWidgets ↔ Nuklear Widget Mapping

| Nuklear Widget | wxWidgets Equivalent |
|---|---|
| `nk_label()` | `wxStaticText` |
| `nk_button_label()` | `wxButton` |
| `nk_checkbox_label()` | `wxCheckBox` |
| `nk_option_label()` | `wxRadioButton` / `wxRadioBox` |
| `nk_combo()` | `wxComboBox` with `wxCB_READONLY` |
| `nk_slider_float()` | `wxSlider` |
| `nk_group_begin()` (scrollable) | `wxScrolledWindow` |
| `nk_list_view` | `wxTextCtrl` multiline read-only, or `wxListCtrl` |
| `nk_fill_circle()` custom draw | `wxPanel` + `wxPaintDC::DrawCircle()` |
| Sine-wave alpha animation | `wxTimer` + `Refresh()` + `wxGCDC` |
| Tab layout (`nk_tab`) | `wxNotebook` |
| `nk_begin()` always-on-top flag | `wxFrame` with `wxSTAY_ON_TOP` |
| Main loop render call | `wxTimer` (33ms drain) |

---

## Appendix B — Common Pitfalls

**Calling wxWidgets from a background thread.** Always use `wxPostEvent()` or the timer drain pattern. Never call `SetLabel()`, `AppendText()`, or any other `wxWindow` method from a thread other than the main thread.

**Static linking on Windows requires `/MT` runtime.** If the wxWidgets libs were built with `/MD` and your Disco code uses `/MT`, the linker will produce multiply-defined symbol errors. Rebuild wxWidgets with matching runtime flags.

**`wxString` vs `std::string` encoding.** wxWidgets strings are Unicode internally. Always use `wxString::FromUTF8(str)` when converting from `std::string`, and `str.ToStdString()` or `str.utf8_string()` going the other direction, to correctly handle any non-ASCII characters in aircraft names or voice model filenames.

**`wxGauge` range.** The ASR confidence from Sherpa is a float 0.0–1.0. Multiply by 100 and round to int before passing to `wxGauge::SetValue()`.

**Checkbox read-only for checklist items.** A `wxCheckBox` cannot be made purely read-only without also visually graying out (disabling). Call `cb->Enable(false)` for already-completed items and leave the active item enabled but not bound to any click handler. The state is driven entirely by voice events.

---

*End of Plan — wxWidget_Plan.md*
