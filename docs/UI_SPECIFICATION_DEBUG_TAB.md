# Disco Flight Assistant — UI Specification Addendum
## Tab 4 — Debug

**Version:** 1.1  
**Target Framework:** C++ / wxWidgets (wx 3.2+)  
**Target OS:** Windows 11  
**Purpose:** Agentic AI implementation reference — Debug tab addition  
**Parent Document:** `UI_SPECIFICATION.md` v1.0

---

## Overview

This document specifies the addition of a fourth tab, **Debug**, to the existing `wxNotebook` defined in `UI_SPECIFICATION.md`. All coordinate conventions, color palettes, typography rules, sizer strategy, and theming behavior defined in the parent document apply here without modification. This addendum is self-contained and should be read alongside the parent document.

---

## Table of Contents

1. [Tab Registration](#1-tab-registration)
2. [Purpose & Functional Description](#2-purpose--functional-description)
3. [Layout Overview](#3-layout-overview)
4. [Element Definitions](#4-element-definitions)
   - 4.1 [Section Header](#41-element-a--section-header)
   - 4.2 [Mode Selector Row](#42-element-b--mode-selector-row)
   - 4.3 [Received Text Box](#43-element-c--received-text-box)
   - 4.4 [DCS-BIOS Code Text Box](#44-element-d--dcs-bios-code-text-box)
   - 4.5 [TTS Status Light and Label](#45-element-e--tts-status-light-and-label)
5. [Functional Behavior — Step by Step](#5-functional-behavior--step-by-step)
   - 5.1 [Educational / Information / Banter Mode Path](#51-educational--information--banter-mode-path)
   - 5.2 [Direct Control / Automation Mode Path](#52-direct-control--automation-mode-path)
   - 5.3 [TTS Light State Management](#53-tts-light-state-management)
6. [Data Flow Diagram](#6-data-flow-diagram)
7. [Color Palette Extensions](#7-color-palette-extensions)
8. [Visual Summary](#8-visual-summary)
9. [wxWidgets Implementation Notes](#9-wxwidgets-implementation-notes)
   - 9.1 [Class Structure](#91-class-structure)
   - 9.2 [Public Interface](#92-public-interface-discodebugpanel)
   - 9.3 [Mode Dropdown Population](#93-mode-dropdown-population)
   - 9.4 [Received Text Box Construction](#94-received-text-box-construction)
   - 9.5 [DCS-BIOS Code Text Box Construction](#95-dcs-bios-code-text-box-construction)
   - 9.6 [TTS Status Light](#96-tts-status-light)
   - 9.7 [Thread Safety](#97-thread-safety)
   - 9.8 [Clear Buttons](#98-clear-buttons)
   - 9.9 [Theming](#99-theming)

---

## 1. Tab Registration

Add the Debug panel as the fourth entry in the existing `wxNotebook`. The notebook tab table from the parent spec (Section 4) must be updated as follows:

| Tab Index | Tab Label | Panel Class |
|---|---|---|
| 0 | `Connection` | `DiscoConnectionPanel` |
| 1 | `Mode` | `DiscoModePanel` |
| 2 | `Sound` | `DiscoSoundPanel` |
| **3** | **`Debug`** | **`DiscoDebugPanel`** |

**Registration code** (inside `DiscoMainFrame` constructor, after existing `AddPage` calls):

```cpp
DiscoDebugPanel* debugPanel = new DiscoDebugPanel(notebook);
notebook->AddPage(debugPanel, wxT("Debug"), false);
```

The `false` argument means this tab is not selected by default on launch. The `Connection` tab (index 0) remains the default selected tab.

---

## 2. Purpose & Functional Description

The Debug tab is a developer and power-user diagnostic surface. It allows the user to:

1. **Select an active mode under test** via a dropdown. This scopes the debug display to a specific operational context.
2. **Monitor ASR (Automatic Speech Recognition) output** — see exactly what text the speech recognition engine transcribed from the microphone in real time.
3. **Monitor DCS-BIOS outbound data** — see the raw command strings or byte sequences sent to DCS-BIOS as a result of voice commands. This field is only active in control-type modes.
4. **Monitor TTS (Text-to-Speech) activity** — a colored indicator light turns green while the TTS engine is actively generating and playing audio output, and returns to red when silent.

This tab is purely observational and diagnostic. It does not send commands or change system state. It reflects what the rest of the application is doing in real time.

---

## 3. Layout Overview

The Debug tab content area is divided into four horizontal bands stacked vertically:

```
+---------------------------------------------------------------+  <- 100% Y
|  [A] Section Header: "Debug Console"                         |
|  [B] Mode: [dropdown v]                                       |
+---------------------------------------------------------------+
|  [C] Received                              [Clear]            |
|  +------------------------------------------------------------+|
|  |  (scrollable read-only text area)                          ||
|  +------------------------------------------------------------+|
+---------------------------------------------------------------+
|  [D] DCS-BIOS Code                         [Clear]            |
|  +------------------------------------------------------------+|
|  |  (scrollable read-only text area)                          ||
|  +------------------------------------------------------------+|
+---------------------------------------------------------------+
|  [E]  (light)  TTS   Speaking/Idle                           |
+---------------------------------------------------------------+  <- 0% Y
```

All elements are contained within a single `wxBoxSizer(wxVERTICAL)` with left and right padding of **5% of panel width** (implemented as a border/spacer in the sizer).

---

## 4. Element Definitions

### Coordinate Reference

All positions use the coordinate system from the parent document Section 2: origin at lower-left of Tab Content Area, X rightward, Y upward, expressed as percentages of Tab Content Area dimensions.

The effective content width after 5% padding on each side is **90% of panel width**.

---

### 4.1 Element A — Section Header

| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label text | `Debug Console` |
| Font | Section Header — Base × 1.25, Bold (per parent spec Section 9) |
| Text alignment | `wxALIGN_LEFT` |
| Bottom-left position | (5%, 91%) |
| Size | (90% width, 6% height) |
| Bottom margin | 2% of panel height spacer below, before Element B |

---

### 4.2 Element B — Mode Selector Row

A horizontal row containing a static label and a `wxChoice` dropdown, contained in a `wxBoxSizer(wxHORIZONTAL)`.

**Row container:**

| Property | Value |
|---|---|
| Layout | `wxBoxSizer(wxHORIZONTAL)` |
| Bottom-left position | (5%, 81%) |
| Size | (90% width, 7% height) |
| Bottom margin | 2% of panel height spacer below, before Element C |

**Element B1 — Mode Label:**

| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label text | `Mode:` |
| Font | Body, normal weight |
| Width within row | 15% of panel width (fixed, proportion 0) |
| Vertical align | `wxALIGN_CENTER_VERTICAL` |

**Element B2 — Mode Dropdown:**

| Property | Value |
|---|---|
| Widget | `wxChoice` |
| ID constant | `ID_DEBUG_MODE_CHOICE` |
| Proportion in horizontal sizer | `1` (expands to fill remaining row width) |
| Vertical align | `wxALIGN_CENTER_VERTICAL` |
| Default selection | Index 0: `-- Select Mode --` |

**Dropdown item list — static, in this exact order:**

| Index | Item String | Corresponding Mode |
|---|---|---|
| 0 | `-- Select Mode --` | Placeholder, no function |
| 1 | `Direct Pilot Control` | Mode 1 |
| 2 | `Pilot Semi-Automation` | Mode 2 |
| 3 | `Information Mode` | Mode 3 |
| 4 | `Educational Mode` | Mode 4 |
| 5 | `Direct WSO/RIO Control` | Mode 5 |
| 6 | `WSO/RIO Task Automation` | Mode 6 |
| 7 | `Banter Mode` | Mode 7 |

**Behavior on selection:**
- Any selection: clear both text boxes (`m_receivedText->Clear()`, `m_dcsText->Clear()`).
- Index 0 selected: disable DCS-BIOS Code box and its Clear button.
- Index 1, 2, 5, 6 selected: enable DCS-BIOS Code box and its Clear button.
- Index 3, 4, 7 selected: disable DCS-BIOS Code box and its Clear button.
- TTS light state is unaffected by selection.
- The dropdown does **not** activate or deactivate modes in the main application — mode enable/disable remains on the Mode tab.

**Event binding:**

```cpp
Bind(wxEVT_CHOICE, &DiscoDebugPanel::OnModeSelected, this, ID_DEBUG_MODE_CHOICE);
```

---

### 4.3 Element C — Received Text Box

Two sub-elements: a header row (C1) and a text area (C2).

**Element C1 — Header Row:**

| Property | Value |
|---|---|
| Layout | `wxBoxSizer(wxHORIZONTAL)` |
| Bottom-left position | (5%, 72%) |
| Size | (90% width, 6% height) |

*C1a — Received Label:*

| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label text | `Received` |
| Font | Sub-Header — Base × 1.1, Normal (per parent spec Section 9) |
| Proportion in row sizer | `1` (expands to fill) |
| Vertical align | `wxALIGN_CENTER_VERTICAL` |

*C1b — Clear Button:*

| Property | Value |
|---|---|
| Widget | `wxButton` |
| ID constant | `ID_DEBUG_CLEAR_RECEIVED` |
| Label | `Clear` |
| Proportion in row sizer | `0` (fixed size) |
| Minimum width | 60 logical pixels |
| Vertical align | `wxALIGN_CENTER_VERTICAL` |
| Action on click | `m_receivedText->Clear()` |

**Element C2 — Received Text Area:**

| Property | Value |
|---|---|
| Widget | `wxTextCtrl` |
| ID constant | `ID_DEBUG_RECEIVED_TEXTCTRL` |
| Style flags | `wxTE_MULTILINE \| wxTE_READONLY \| wxTE_RICH2` |
| Bottom-left position | (5%, 40%) |
| Size | (90% width, 30% height) |
| Proportion in vertical sizer | `3` (taller than DCS-BIOS box) |
| Default content | Empty |
| Word wrap | Yes (do not use `wxTE_DONTWRAP`) |
| Auto-scroll | After each `AppendText()` call, call `ShowPosition(GetLastPosition())` |
| Font | Monospace — `wxFont(BASE_PT, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL)` |
| Background color | `COL_TEXTBOX_BG` (see Section 7) |
| Foreground color | `COL_TEXT_PRIMARY` (from active palette) |

**Content format** — each ASR result appended as a new line:

```
[HH:MM:SS]  <transcribed text>
```

Example content:
```
[14:32:01]  how do I set my heading
[14:32:45]  master arm on
[14:33:10]  radar to standby
```

- Use `AppendText()` — do not use `SetValue()` — history accumulates until manually cleared.
- Append a trailing `\n` after each entry.

---

### 4.4 Element D — DCS-BIOS Code Text Box

Mirrors Element C in structure: header row (D1) plus text area (D2).

**Element D1 — Header Row:**

| Property | Value |
|---|---|
| Layout | `wxBoxSizer(wxHORIZONTAL)` |
| Bottom-left position | (5%, 35%) |
| Size | (90% width, 6% height) |

*D1a — DCS-BIOS Code Label:*

| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label text | `DCS-BIOS Code` |
| Font | Sub-Header — Base × 1.1, Normal |
| Proportion in row sizer | `1` (expands) |
| Vertical align | `wxALIGN_CENTER_VERTICAL` |

*D1b — Clear Button:*

| Property | Value |
|---|---|
| Widget | `wxButton` |
| ID constant | `ID_DEBUG_CLEAR_DCSBIOS` |
| Label | `Clear` |
| Proportion in row sizer | `0` (fixed size) |
| Minimum width | 60 logical pixels |
| Vertical align | `wxALIGN_CENTER_VERTICAL` |
| Action on click | `m_dcsText->Clear()` |

**Element D2 — DCS-BIOS Code Text Area:**

| Property | Value |
|---|---|
| Widget | `wxTextCtrl` |
| ID constant | `ID_DEBUG_DCS_TEXTCTRL` |
| Style flags | `wxTE_MULTILINE \| wxTE_READONLY \| wxTE_RICH2 \| wxTE_DONTWRAP \| wxHSCROLL` |
| Bottom-left position | (5%, 12%) |
| Size | (90% width, 21% height) |
| Proportion in vertical sizer | `2` (shorter than Received box) |
| Default content | Empty |
| Word wrap | No (`wxTE_DONTWRAP`) — DCS-BIOS command strings should not wrap |
| Auto-scroll | After each `AppendText()` call, call `ShowPosition(GetLastPosition())` |
| Font | Monospace — same font as Received text area |
| Background color | `COL_TEXTBOX_BG` (see Section 7) |
| Foreground color | `COL_TEXT_DCS` (see Section 7) — blue accent to distinguish from Received |
| Default enabled state | `false` — grayed until a DCS-BIOS-capable mode is selected |

**Content format** — each DCS-BIOS transmission appended as a new line:

```
[HH:MM:SS]  <DCS-BIOS command string>
```

Example content:
```
[14:32:45]  UFC_MASTER_ARM 1
[14:33:10]  RADAR_MODE 2
[14:33:55]  WEAPON_SELECT 0
```

**Enabled/disabled state by mode index:**

| Mode Index | Mode Name | DCS-BIOS Box State |
|---|---|---|
| 0 | -- Select Mode -- | Disabled |
| 1 | Direct Pilot Control | **Enabled** |
| 2 | Pilot Semi-Automation | **Enabled** |
| 3 | Information Mode | Disabled |
| 4 | Educational Mode | Disabled |
| 5 | Direct WSO/RIO Control | **Enabled** |
| 6 | WSO/RIO Task Automation | **Enabled** |
| 7 | Banter Mode | Disabled |

Both `m_dcsText` and `m_clearDcsBtn` must be enabled or disabled together.

---

### 4.5 Element E — TTS Status Light and Label

A horizontal row at the bottom of the panel. Uses a `wxBoxSizer(wxHORIZONTAL)`.

**Element E — Row Container:**

| Property | Value |
|---|---|
| Layout | `wxBoxSizer(wxHORIZONTAL)` |
| Bottom-left position | (5%, 2%) |
| Size | (90% width, 8% height) |
| Top margin | 1% panel height spacer above this row |
| Vertical alignment of children | `wxALIGN_CENTER_VERTICAL` |

**Element E1 — TTS Status Light:**

| Property | Value |
|---|---|
| Widget | `DiscoStatusLight` — reuse the custom `wxPanel` subclass defined in parent spec Section 11.3 |
| Shape | Filled circle |
| Diameter | `min(panelW * 0.04, panelH * 0.07)` computed in `OnSize` / sizer |
| Minimum size | `wxSize(14, 14)` |
| Color — TTS Active | `#00CC44` — `wxColour(0, 204, 68)` — Green |
| Color — TTS Idle | `#CC2200` — `wxColour(204, 34, 0)` — Red |
| Border | 1px solid `wxColour(100, 100, 100)` |
| Default state | Idle (Red) — `SetConnected(false)` |
| Right margin | 8 logical pixel spacer between E1 and E2 |

**Element E2 — TTS Label:**

| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label text | `TTS` |
| Font | Body, normal weight |
| Right margin | 16 logical pixel spacer between E2 and E3 |

**Element E3 — TTS Status Text:**

| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label — TTS Active | `Speaking` |
| Label — TTS Idle | `Idle` |
| Font | Caption — Base × 0.85 |
| Foreground — Active | `wxColour(0, 204, 68)` — Green |
| Foreground — Idle | `COL_TEXT_SECONDARY` from active palette |

The `DiscoStatusLight::SetConnected(bool)` method from the parent spec is reused. `true` = TTS active = green. `false` = TTS idle = red.

---

## 5. Functional Behavior — Step by Step

This section describes the complete sequence of UI state changes for each usage path. The implementation must expose hooks so that the Debug panel receives signals from ASR, DCS-BIOS, and TTS subsystems.

---

### 5.1 Educational / Information / Banter Mode Path

**Applicable modes:** Educational Mode (4), Information Mode (3), Banter Mode (7)

These modes produce TTS spoken responses only — no DCS-BIOS output is generated.

**Step 1 — User selects mode:**
- User opens the Debug tab and selects `Educational Mode` from the dropdown.
- `OnModeSelected()` fires.
- `m_receivedText->Clear()` and `m_dcsText->Clear()` are called.
- `m_dcsText->Enable(false)` — DCS-BIOS Code box is grayed.
- `m_clearDcsBtn->Enable(false)`.
- TTS light remains Red (Idle).

**Step 2 — User speaks a query:**
- User speaks: *"how do I set my heading?"*
- ASR engine finishes transcribing.
- ASR subsystem calls `DiscoDebugPanel::AppendReceived("how do I set my heading")`.
- Received text box displays: `[14:32:01]  how do I set my heading`
- Received text box auto-scrolls to bottom.

**Step 3 — TTS begins:**
- Application processes query and begins generating a spoken response.
- TTS engine calls `DiscoDebugPanel::SetTTSActive(true)`.
- E1 light changes: Red → **Green**.
- E3 label changes: `Idle` → **`Speaking`** (text color → green).

**Step 4 — TTS ends:**
- TTS engine finishes audio playback.
- TTS engine calls `DiscoDebugPanel::SetTTSActive(false)`.
- E1 light changes: Green → **Red**.
- E3 label changes: `Speaking` → **`Idle`** (text color → secondary).

**Step 5 — Repeat:**
- User speaks again; steps 2–4 repeat, appending new entries to Received.

---

### 5.2 Direct Control / Automation Mode Path

**Applicable modes:** Direct Pilot Control (1), Pilot Semi-Automation (2), Direct WSO/RIO Control (5), WSO/RIO Task Automation (6)

These modes produce DCS-BIOS output. TTS may also fire for optional confirmations.

**Step 1 — User selects mode:**
- User selects `Direct Pilot Control` from the dropdown.
- `OnModeSelected()` fires.
- Both text boxes are cleared.
- `m_dcsText->Enable(true)` — DCS-BIOS Code box becomes active (normal colors restored).
- `m_clearDcsBtn->Enable(true)`.
- TTS light remains Red (Idle).

**Step 2 — User speaks a command:**
- User speaks: *"master arm on"*
- ASR engine finishes transcribing.
- ASR subsystem calls `DiscoDebugPanel::AppendReceived("master arm on")`.
- Received text box displays: `[14:32:45]  master arm on`
- Received text box auto-scrolls.

**Step 3 — DCS-BIOS command sent:**
- Application resolves the voice command to a DCS-BIOS instruction.
- DCS-BIOS subsystem sends the command over UDP to DCS World.
- DCS-BIOS subsystem also calls `DiscoDebugPanel::AppendDCSBIOS("UFC_MASTER_ARM 1")`.
- DCS-BIOS Code text box displays: `[14:32:45]  UFC_MASTER_ARM 1` (in blue accent text).
- DCS-BIOS Code text box auto-scrolls.

**Step 4 — Optional TTS confirmation:**
- If the application is configured to confirm commands verbally:
  - TTS engine calls `SetTTSActive(true)` → light Green, label `Speaking`.
  - TTS finishes → `SetTTSActive(false)` → light Red, label `Idle`.
- If no TTS confirmation: TTS light remains Red throughout.

**Step 5 — Repeat:**
- Each subsequent voice command appends to both text boxes independently.

---

### 5.3 TTS Light State Management

The TTS light reflects the real-time state of the TTS audio output pipeline — not ASR, not DCS-BIOS. Rules:

| Condition | Light | Status Text |
|---|---|---|
| Application started, TTS idle | Red | `Idle` |
| TTS engine begins audio playback | Green | `Speaking` |
| TTS engine finishes audio playback | Red | `Idle` |
| TTS engine encounters an error | Red | `Idle` |
| Debug tab not currently visible | State maintained in memory; light reflects current state when tab becomes visible |

The TTS light is **independent of the mode dropdown selection**. It reflects TTS state regardless of which mode is selected.

---

## 6. Data Flow Diagram

```
  [Microphone]
       |
       v
  [ASR Engine]  -- transcribed text string -->
       |
       v
  DiscoDebugPanel::AppendReceived(text)
       |
       +---> [C2] Received text box
               timestamped, appended, auto-scrolled


  [Voice Command Resolver]
       |
       v
  [DCS-BIOS Sender] -- command string sent over UDP --> [DCS World]
       |
       +---> DiscoDebugPanel::AppendDCSBIOS(text)
                   |
                   +---> [D2] DCS-BIOS Code text box
                           timestamped, appended, auto-scrolled (blue text)


  [TTS Engine]
       |
       +-- on playback start --> DiscoDebugPanel::SetTTSActive(true)
       |                               |
       |                               +--> [E1] Light = Green
       |                               +--> [E3] Label = "Speaking" (green)
       |
       +-- on playback end  --> DiscoDebugPanel::SetTTSActive(false)
                                       |
                                       +--> [E1] Light = Red
                                       +--> [E3] Label = "Idle" (secondary color)
```

---

## 7. Color Palette Extensions

The following color tokens extend both palettes in parent spec Section 8. Add them to the `DiscoTheme` struct.

| Token | Role | Light Mode Hex | Light Mode wxColour | Dark Mode Hex | Dark Mode wxColour |
|---|---|---|---|---|---|
| `COL_TEXTBOX_BG` | Background of both text areas | `#F5F5F5` | `wxColour(245, 245, 245)` | `#141414` | `wxColour(20, 20, 20)` |
| `COL_TEXT_DCS` | Foreground of DCS-BIOS Code text area | `#003399` | `wxColour(0, 51, 153)` | `#66AAFF` | `wxColour(102, 170, 255)` |

**Rationale:**
- `COL_TEXTBOX_BG` is slightly offset from the panel background, making text area bounds visible without a heavy border.
- `COL_TEXT_DCS` uses blue to visually distinguish DCS-BIOS output from neutral primary text in the Received box. Dark navy in light mode; sky blue in dark mode. Both are readable on their respective `COL_TEXTBOX_BG` backgrounds.

---

## 8. Visual Summary

**Educational Mode selected — TTS active:**

```
+---------------------------------------------------------------+
|  Debug Console                                                |
|  Mode:  [ Educational Mode                           v ]      |
|                                                               |
|  Received                                        [ Clear ]    |
|  +-----------------------------------------------------------+ |
|  | [14:32:01]  how do I set my heading                      | |
|  | [14:33:22]  walk me through engine startup               | |
|  |                                                           | |
|  +-----------------------------------------------------------+ |
|                                                               |
|  DCS-BIOS Code                                   [ Clear ]    |
|  +-----------------------------------------------------------+ |
|  | (disabled - grayed - no output in this mode)             | |
|  +-----------------------------------------------------------+ |
|                                                               |
|  (green circle)  TTS   Speaking                               |
+---------------------------------------------------------------+
```

**Direct Pilot Control selected — TTS idle:**

```
+---------------------------------------------------------------+
|  Debug Console                                                |
|  Mode:  [ Direct Pilot Control                       v ]      |
|                                                               |
|  Received                                        [ Clear ]    |
|  +-----------------------------------------------------------+ |
|  | [14:32:45]  master arm on                                | |
|  | [14:33:10]  radar to standby                             | |
|  +-----------------------------------------------------------+ |
|                                                               |
|  DCS-BIOS Code                                   [ Clear ]    |
|  +-----------------------------------------------------------+ |
|  | [14:32:45]  UFC_MASTER_ARM 1          <- blue text       | |
|  | [14:33:10]  RADAR_MODE 2              <- blue text       | |
|  +-----------------------------------------------------------+ |
|                                                               |
|  (red circle)  TTS   Idle                                     |
+---------------------------------------------------------------+
```

---

## 9. wxWidgets Implementation Notes

### 9.1 Class Structure

Create two new files: `DiscoDebugPanel.h` and `DiscoDebugPanel.cpp`. The `DiscoStatusLight` class from the parent spec (Section 11.3) is reused without modification.

```cpp
// DiscoDebugPanel.h
#pragma once
#include <wx/wx.h>
#include <wx/choice.h>
#include <wx/textctrl.h>
#include "DiscoStatusLight.h"
#include "DiscoTheme.h"

// Add these IDs to your global ID enum or header
enum DiscoDebugIDs {
    ID_DEBUG_MODE_CHOICE        = wxID_HIGHEST + 100,
    ID_DEBUG_CLEAR_RECEIVED     = wxID_HIGHEST + 101,
    ID_DEBUG_CLEAR_DCSBIOS      = wxID_HIGHEST + 102,
    ID_DEBUG_RECEIVED_TEXTCTRL  = wxID_HIGHEST + 103,
    ID_DEBUG_DCS_TEXTCTRL       = wxID_HIGHEST + 104,
};

class DiscoDebugPanel : public wxPanel {
public:
    explicit DiscoDebugPanel(wxWindow* parent);

    // Called by ASR subsystem — must be called on main thread or via wxQueueEvent
    void AppendReceived(const wxString& text);

    // Called by DCS-BIOS subsystem — must be called on main thread or via wxQueueEvent
    void AppendDCSBIOS(const wxString& text);

    // Called by TTS engine — must be called on main thread or via wxQueueEvent
    void SetTTSActive(bool active);

    // Called by theme switcher in DiscoMainFrame
    void ApplyTheme(const DiscoTheme& theme);

private:
    wxChoice*         m_modeChoice;
    wxTextCtrl*       m_receivedText;
    wxTextCtrl*       m_dcsText;
    wxButton*         m_clearReceivedBtn;
    wxButton*         m_clearDcsBtn;
    DiscoStatusLight* m_ttsLight;
    wxStaticText*     m_ttsStatusLabel;
    DiscoTheme        m_currentTheme;

    // Returns true if the given mode index produces DCS-BIOS output
    bool IsDCSBIOSMode(int modeIndex) const;

    // Returns current time formatted as "[HH:MM:SS]"
    wxString GetTimestamp() const;

    void OnModeSelected(wxCommandEvent& evt);
    void OnClearReceived(wxCommandEvent& evt);
    void OnClearDCS(wxCommandEvent& evt);

    wxDECLARE_EVENT_TABLE();
};
```

---

### 9.2 Public Interface (DiscoDebugPanel)

```cpp
// DiscoDebugPanel.cpp

wxString DiscoDebugPanel::GetTimestamp() const {
    return wxDateTime::Now().Format("[%H:%M:%S]");
}

void DiscoDebugPanel::AppendReceived(const wxString& text) {
    m_receivedText->AppendText(GetTimestamp() + wxT("  ") + text + wxT("\n"));
    m_receivedText->ShowPosition(m_receivedText->GetLastPosition());
}

void DiscoDebugPanel::AppendDCSBIOS(const wxString& text) {
    if (!m_dcsText->IsEnabled()) return;  // Guard: mode does not produce DCS output
    m_dcsText->AppendText(GetTimestamp() + wxT("  ") + text + wxT("\n"));
    m_dcsText->ShowPosition(m_dcsText->GetLastPosition());
}

void DiscoDebugPanel::SetTTSActive(bool active) {
    m_ttsLight->SetConnected(active);  // green if active, red if idle
    m_ttsStatusLabel->SetLabel(active ? wxT("Speaking") : wxT("Idle"));
    m_ttsStatusLabel->SetForegroundColour(
        active ? wxColour(0, 204, 68) : m_currentTheme.textSecondary
    );
    m_ttsStatusLabel->Refresh();
}

bool DiscoDebugPanel::IsDCSBIOSMode(int idx) const {
    return (idx == 1 || idx == 2 || idx == 5 || idx == 6);
}

void DiscoDebugPanel::OnModeSelected(wxCommandEvent& evt) {
    int sel = m_modeChoice->GetSelection();
    m_receivedText->Clear();
    m_dcsText->Clear();
    bool dcsModeActive = IsDCSBIOSMode(sel);
    m_dcsText->Enable(dcsModeActive);
    m_clearDcsBtn->Enable(dcsModeActive);
}
```

---

### 9.3 Mode Dropdown Population

In `DiscoDebugPanel` constructor, populate `wxChoice` before the window is shown:

```cpp
static const wxString kModeNames[] = {
    wxT("-- Select Mode --"),
    wxT("Direct Pilot Control"),
    wxT("Pilot Semi-Automation"),
    wxT("Information Mode"),
    wxT("Educational Mode"),
    wxT("Direct WSO/RIO Control"),
    wxT("WSO/RIO Task Automation"),
    wxT("Banter Mode"),
};
for (const auto& name : kModeNames) {
    m_modeChoice->Append(name);
}
m_modeChoice->SetSelection(0);
```

---

### 9.4 Received Text Box Construction

```cpp
int basePt = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT).GetPointSize();
wxFont monoFont(basePt, wxFONTFAMILY_TELETYPE,
                wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);

m_receivedText = new wxTextCtrl(
    this, ID_DEBUG_RECEIVED_TEXTCTRL, wxEmptyString,
    wxDefaultPosition, wxDefaultSize,
    wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2
);
m_receivedText->SetFont(monoFont);
// Colors set via ApplyTheme() after construction
```

---

### 9.5 DCS-BIOS Code Text Box Construction

```cpp
m_dcsText = new wxTextCtrl(
    this, ID_DEBUG_DCS_TEXTCTRL, wxEmptyString,
    wxDefaultPosition, wxDefaultSize,
    wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 | wxTE_DONTWRAP | wxHSCROLL
);
m_dcsText->SetFont(monoFont);  // Same monospace font as Received
m_dcsText->Enable(false);      // Disabled until a DCS-BIOS mode is selected
m_clearDcsBtn->Enable(false);  // Clear button mirrors enabled state
// Colors set via ApplyTheme() after construction
```

---

### 9.6 TTS Status Light

`DiscoStatusLight` is identical to the class in the parent spec Section 11.3. Reuse it without modification. Instantiate for the TTS indicator:

```cpp
m_ttsLight = new DiscoStatusLight(this);
m_ttsLight->SetMinSize(wxSize(14, 14));
m_ttsLight->SetConnected(false);  // Default: idle / red
```

`SetConnected(true)` = TTS active = Green.  
`SetConnected(false)` = TTS idle = Red.

To support calling `IsConnected()` from `ApplyTheme()`, add a `bool m_connected` getter to `DiscoStatusLight` if not already present:

```cpp
bool DiscoStatusLight::IsConnected() const { return m_connected; }
```

---

### 9.7 Thread Safety

ASR, DCS-BIOS, and TTS subsystems may run on background threads. **Never call `AppendReceived()`, `AppendDCSBIOS()`, or `SetTTSActive()` directly from a background thread.** Marshal to the main thread using `wxQueueEvent`.

**Define custom events** (in a shared header, e.g., `DiscoEvents.h`):

```cpp
wxDECLARE_EVENT(EVT_DEBUG_ASR_RECEIVED,  wxCommandEvent);
wxDECLARE_EVENT(EVT_DEBUG_DCSBIOS_SENT,  wxCommandEvent);
wxDECLARE_EVENT(EVT_DEBUG_TTS_STATE,     wxCommandEvent);
```

**From background threads:**

```cpp
// ASR thread — post transcribed text
auto* evt = new wxCommandEvent(EVT_DEBUG_ASR_RECEIVED);
evt->SetString(transcribedText);
wxQueueEvent(debugPanelPtr, evt);

// DCS-BIOS thread — post command string
auto* evt2 = new wxCommandEvent(EVT_DEBUG_DCSBIOS_SENT);
evt2->SetString(commandString);
wxQueueEvent(debugPanelPtr, evt2);

// TTS thread — post active state (use int: 1=active, 0=idle)
auto* evt3 = new wxCommandEvent(EVT_DEBUG_TTS_STATE);
evt3->SetInt(isActive ? 1 : 0);
wxQueueEvent(debugPanelPtr, evt3);
```

**Bind in DiscoDebugPanel constructor:**

```cpp
Bind(EVT_DEBUG_ASR_RECEIVED, [this](wxCommandEvent& e) {
    AppendReceived(e.GetString());
});
Bind(EVT_DEBUG_DCSBIOS_SENT, [this](wxCommandEvent& e) {
    AppendDCSBIOS(e.GetString());
});
Bind(EVT_DEBUG_TTS_STATE, [this](wxCommandEvent& e) {
    SetTTSActive(e.GetInt() != 0);
});
```

---

### 9.8 Clear Buttons

```cpp
void DiscoDebugPanel::OnClearReceived(wxCommandEvent&) {
    m_receivedText->Clear();
}

void DiscoDebugPanel::OnClearDCS(wxCommandEvent&) {
    m_dcsText->Clear();
}

// Bind in constructor:
Bind(wxEVT_BUTTON, &DiscoDebugPanel::OnClearReceived, this, ID_DEBUG_CLEAR_RECEIVED);
Bind(wxEVT_BUTTON, &DiscoDebugPanel::OnClearDCS,      this, ID_DEBUG_CLEAR_DCSBIOS);
```

---

### 9.9 Theming

`DiscoMainFrame`'s recursive `ApplyTheme()` call must include the Debug panel. Additionally, `DiscoDebugPanel::ApplyTheme()` must manually set colors on `wxTextCtrl` widgets because they do not reliably inherit background color from their parent on Windows:

```cpp
void DiscoDebugPanel::ApplyTheme(const DiscoTheme& theme) {
    m_currentTheme = theme;

    // Panel background and text
    SetBackgroundColour(theme.background);
    SetForegroundColour(theme.textPrimary);

    // Text areas require explicit color assignment
    m_receivedText->SetBackgroundColour(theme.textboxBg);
    m_receivedText->SetForegroundColour(theme.textPrimary);

    m_dcsText->SetBackgroundColour(theme.textboxBg);
    m_dcsText->SetForegroundColour(theme.textDCS);

    // Propagate to remaining children (labels, buttons, dropdown)
    for (auto* node = GetChildren().GetFirst(); node; node = node->GetNext()) {
        wxWindow* child = node->GetData();
        // Skip text controls — already handled above
        if (child != m_receivedText && child != m_dcsText) {
            child->SetBackgroundColour(theme.background);
            child->SetForegroundColour(theme.textPrimary);
        }
    }

    // Restore TTS label color to correct state after bulk override above
    bool ttsActive = m_ttsLight->IsConnected();
    m_ttsStatusLabel->SetForegroundColour(
        ttsActive ? wxColour(0, 204, 68) : theme.textSecondary
    );

    Refresh();
    Update();
}
```

**Required additions to `DiscoTheme` struct** (from parent spec):

```cpp
struct DiscoTheme {
    wxColour background;
    wxColour textPrimary;
    wxColour textSecondary;
    wxColour border;
    wxColour line;
    wxColour tabBg;
    // --- Add these two new fields ---
    wxColour textboxBg;   // COL_TEXTBOX_BG
    wxColour textDCS;     // COL_TEXT_DCS
};

// Light mode values:
lightTheme.textboxBg = wxColour(245, 245, 245);
lightTheme.textDCS   = wxColour(0, 51, 153);

// Dark mode values:
darkTheme.textboxBg  = wxColour(20, 20, 20);
darkTheme.textDCS    = wxColour(102, 170, 255);
```

---

*End of Debug Tab Addendum — Disco Flight Assistant UI Specification v1.1*
