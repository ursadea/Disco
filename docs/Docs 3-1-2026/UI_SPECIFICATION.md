# Disco Flight Assistant — UI Specification
**Version:** 1.0  
**Target Framework:** C++ / wxWidgets (wx 3.2+)  
**Target OS:** Windows 11  
**Purpose:** Agentic AI implementation reference

---

## Table of Contents
1. [Window & Layout Overview](#1-window--layout-overview)
2. [Coordinate System](#2-coordinate-system)
3. [Menu Bar](#3-menu-bar)
4. [Tab Navigation](#4-tab-navigation)
5. [Tab 1 — Connection](#5-tab-1--connection)
6. [Tab 2 — Mode](#6-tab-2--mode)
7. [Tab 3 — Sound](#7-tab-3--sound)
8. [Color Palettes](#8-color-palettes)
9. [Typography & Fonts](#9-typography--fonts)
10. [Responsive Sizing Rules](#10-responsive-sizing-rules)
11. [wxWidgets Implementation Notes](#11-wxwidgets-implementation-notes)

---

## 1. Window & Layout Overview

| Property | Value |
|---|---|
| Default window size | 640 × 480 logical pixels |
| Minimum window size | 480 × 360 logical pixels |
| Resizable | Yes |
| Title bar text | `Disco Flight Assistant` |
| Menu bar | Yes (see Section 3) |
| Tab control | `wxNotebook` docked below menu bar, spanning full window width |
| Status bar | None |

The window is divided vertically into three regions (top to bottom):
1. **Menu Bar** — system-provided height (~5% of window height)
2. **Tab Bar** (`wxNotebook` tab strip) — system-provided height (~6% of window height)
3. **Tab Content Area** — remaining height (~89% of window height), full width

All element positions in Sections 5–7 are expressed as percentages of the **Tab Content Area** dimensions, with origin (0%, 0%) at the **lower-left corner** of the Tab Content Area.

---

## 2. Coordinate System

```
(0%, 100%) ─────────────────────────────── (100%, 100%)
     │                                              │
     │            Tab Content Area                 │
     │                                              │
(0%,   0%) ─────────────────────────────── (100%,   0%)
```

- **X axis:** 0% = left edge, 100% = right edge
- **Y axis:** 0% = bottom edge, 100% = top edge
- All positions refer to the **bottom-left corner** of each element
- All sizes are expressed as `(width %, height %)`

---

## 3. Menu Bar

The menu bar is a standard `wxMenuBar` attached to the `wxFrame`. It contains three menus.

### 3.1 File Menu (`wxMenu`)

| Menu Item | ID Constant | Accelerator | Action |
|---|---|---|---|
| Exit | `ID_FILE_EXIT` | `Alt+F4` | Call `Close(true)` on main frame |

### 3.2 View Menu (`wxMenu`)

| Menu Item | ID Constant | Type | Action |
|---|---|---|---|
| Light Mode | `ID_VIEW_LIGHT` | `wxITEM_RADIO` | Apply Light color palette (see Section 8.1), store preference |
| Dark Mode | `ID_VIEW_DARK` | `wxITEM_RADIO` | Apply Dark color palette (see Section 8.2), store preference |

- Light Mode is checked by default on first launch.
- Use `wxITEM_RADIO` so only one can be selected at a time.
- On selection, recursively call `SetBackgroundColour` / `SetForegroundColour` on all child windows and call `Refresh()` + `Update()` on the frame.

### 3.3 Help Menu (`wxMenu`)

| Menu Item | ID Constant | Accelerator | Action |
|---|---|---|---|
| Commands | `ID_HELP_COMMANDS` | None | Open a `wxDialog` or browser URL showing voice command reference |
| Documentation | `ID_HELP_DOCS` | None | Open a `wxDialog` or browser URL showing full documentation |

> **Implementation note:** For the initial version, both Help items may open a `wxMessageDialog` with placeholder text: `"Documentation coming soon."` This can be replaced with `wxLaunchDefaultBrowser(url)` when URLs are available.

---

## 4. Tab Navigation

Use `wxNotebook` with `wxNB_TOP` style (tabs along the top of the content area). The notebook spans 100% of the window width and fills all available height below the menu bar.

| Tab Index | Tab Label | Panel Class (suggested) |
|---|---|---|
| 0 | `Connection` | `DiscoConnectionPanel` |
| 1 | `Mode` | `DiscoModePanel` |
| 2 | `Sound` | `DiscoSoundPanel` |

Tab labels use the default system font at normal weight. No icons on tabs.

---

## 5. Tab 1 — Connection

### 5.1 Purpose
Displays UDP connection status to DCS-BIOS and the currently connected aircraft module.

### 5.2 Layout Description

All elements are horizontally centered within the Tab Content Area. The group of elements is vertically centered as a block. Use a vertical `wxBoxSizer` with `wxALIGN_CENTER_HORIZONTAL` for the panel, and a nested `wxBoxSizer(wxHORIZONTAL)` for the status row.

### 5.3 Element Definitions

#### Element A — Section Header Label
| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label text | `DCS-BIOS Connection` |
| Font | Section header (see Section 9) |
| Alignment | Horizontally centered |
| Bottom-left position | (25%, 72%) |
| Size | (50% width, 6% height) |
| Text alignment | `wxALIGN_CENTER` |

---

#### Element B — Connection Status Row
A horizontal row containing Element C (light) and Element D (status label), centered as a unit.

| Property | Value |
|---|---|
| Layout | `wxBoxSizer(wxHORIZONTAL)` with `wxALIGN_CENTER_VERTICAL` |
| Bottom-left position (row) | (25%, 58%) |
| Size (row) | (50% width, 10% height) |
| Internal spacing between C and D | 3% of panel width |

---

#### Element C — Connection Status Light
| Property | Value |
|---|---|
| Widget | Custom `wxPanel` subclass drawn via `wxPaintDC` as a filled circle |
| Shape | Circle |
| Diameter | 5% of panel width (maintain aspect ratio — use `min(panelW * 0.05, panelH * 0.08)` in pixels) |
| Color — Connected | `#00CC44` (Green, both modes) |
| Color — Disconnected | `#CC2200` (Red, both modes) |
| Border | 1px solid, color matches current mode border color (see Section 8) |
| Default state | Disconnected (Red) |
| Vertical alignment | Centered within the status row |

> **Implementation note:** Subclass `wxPanel`, override `OnPaint`. In the paint handler, compute a square region, inscribe a circle using `dc.DrawEllipse()`. Fill with green or red based on connection state. Expose a `SetConnected(bool)` method that stores state and calls `Refresh()`.

---

#### Element D — Status Text Label
| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label — Connected | `Connected` |
| Label — Disconnected | `Not Connected` |
| Font | Body (see Section 9) |
| Foreground color | Inherits from current palette (see Section 8) |
| Vertical alignment | Centered within the status row |

---

#### Element E — Separator Line
| Property | Value |
|---|---|
| Widget | `wxStaticLine(wxLI_HORIZONTAL)` |
| Bottom-left position | (15%, 52%) |
| Size | (70% width, 1% height) |
| Color | Current palette border/line color |

---

#### Element F — Aircraft Module Section Label
| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label text | `Active Aircraft Module` |
| Font | Sub-header (see Section 9) |
| Alignment | Horizontally centered |
| Bottom-left position | (25%, 42%) |
| Size | (50% width, 5% height) |
| Text alignment | `wxALIGN_CENTER` |

---

#### Element G — Aircraft Module Value Label
| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label — Module detected | e.g., `F-14 Tomcat` or `F-4E Phantom II` |
| Label — No module | `None Detected` |
| Font | Body, bold weight |
| Alignment | Horizontally centered |
| Bottom-left position | (25%, 33%) |
| Size | (50% width, 6% height) |
| Text alignment | `wxALIGN_CENTER` |

---

#### Element H — UDP Port Info Label
| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label text | `UDP Port: 7778` (or configured port) |
| Font | Caption (see Section 9) |
| Alignment | Horizontally centered |
| Bottom-left position | (30%, 22%) |
| Size | (40% width, 5% height) |
| Text alignment | `wxALIGN_CENTER` |
| Foreground color | Muted/secondary text color (see Section 8) |

---

### 5.4 Connection Tab — Visual Summary

```
┌──────────────────────────────────────────────────────────┐
│                                                          │
│                   DCS-BIOS Connection       [A]          │
│                                                          │
│              ●  Connected / Not Connected   [C][D]        │
│          ────────────────────────────────               [E]
│                  Active Aircraft Module     [F]          │
│                      F-14 Tomcat            [G]          │
│                                                          │
│                      UDP Port: 7778         [H]          │
│                                                          │
└──────────────────────────────────────────────────────────┘
```

---

## 6. Tab 2 — Mode

### 6.1 Purpose
Allows the user to enable or disable each of the seven Disco operating modes. Banter Mode includes an intensity slider.

### 6.2 Layout Description

Use a vertical `wxBoxSizer` with uniform spacing. All rows are horizontally centered as a group. The group occupies approximately 80% of the panel width centered horizontally (left margin 10%, right margin 10%). Vertical distribution: the block of 7 mode rows fills from approximately 88% down to 8% of panel height, evenly spaced.

Each mode occupies one row. Each row contains:
- A `wxCheckBox` (left-aligned within the group)
- A `wxStaticText` description (immediately right of the checkbox, same baseline)

Banter Mode (row 7) adds a sub-row beneath it containing a slider group.

### 6.3 Mode Row Definitions

Row height per mode (excluding Banter sub-row): **10% of panel height**  
Vertical gap between rows: **2% of panel height**  
Left edge of all rows: **10% of panel width**  
Right edge of all rows: **90% of panel width**

#### Row Layout within each Mode Row
| Sub-element | Widget | Left offset from row left | Width | Vertical center |
|---|---|---|---|---|
| Checkbox | `wxCheckBox` with label = Mode Name (bold) | 0% | 30% | Centered in row |
| Description | `wxStaticText` | 32% | 58% | Centered in row |

---

#### Mode 1 — Direct Pilot Control
| Property | Value |
|---|---|
| Checkbox label | `Direct Pilot Control` |
| Default state | Checked |
| Description | `Map voice commands directly to individual cockpit controls.` |
| Row bottom-left | (10%, 83%) |
| Row size | (80%, 8%) |

---

#### Mode 2 — Pilot Semi-Automation
| Property | Value |
|---|---|
| Checkbox label | `Pilot Semi-Automation` |
| Default state | Checked |
| Description | `Execute multi-step cockpit sequences from a single intent phrase.` |
| Row bottom-left | (10%, 72%) |
| Row size | (80%, 8%) |

---

#### Mode 3 — Information Mode
| Property | Value |
|---|---|
| Checkbox label | `Information Mode` |
| Default state | Unchecked |
| Description | `Query aircraft state and mission data (experimental).` |
| Row bottom-left | (10%, 61%) |
| Row size | (80%, 8%) |

---

#### Mode 4 — Educational Mode
| Property | Value |
|---|---|
| Checkbox label | `Educational Mode` |
| Default state | Unchecked |
| Description | `Step-by-step instructional guidance through procedures.` |
| Row bottom-left | (10%, 50%) |
| Row size | (80%, 8%) |

---

#### Mode 5 — Direct WSO/RIO Control
| Property | Value |
|---|---|
| Checkbox label | `Direct WSO/RIO Control` |
| Default state | Checked |
| Description | `Voice manipulation of back-seat systems and radar.` |
| Row bottom-left | (10%, 39%) |
| Row size | (80%, 8%) |

---

#### Mode 6 — WSO/RIO Task Automation
| Property | Value |
|---|---|
| Checkbox label | `WSO/RIO Task Automation` |
| Default state | Checked |
| Description | `Autonomous multi-step targeting and weapon employment sequences.` |
| Row bottom-left | (10%, 28%) |
| Row size | (80%, 8%) |

---

#### Mode 7 — Banter Mode
| Property | Value |
|---|---|
| Checkbox label | `Banter Mode` |
| Default state | Checked |
| Description | `Context-aware immersive crew commentary overlay.` |
| Row bottom-left | (10%, 17%) |
| Row size | (80%, 8%) |

**Banter Sub-Row — Intensity Slider:**

Positioned immediately below the Banter Mode row.

| Property | Value |
|---|---|
| Sub-row bottom-left | (10%, 8%) |
| Sub-row size | (80%, 8%) |
| Left label widget | `wxStaticText`, label = `Less`, right-aligned within its cell |
| Left label position within sub-row | left offset 22%, width 8%, vertically centered |
| Slider widget | `wxSlider` |
| Slider position within sub-row | left offset 32%, width 36%, vertically centered |
| Slider style | `wxSL_HORIZONTAL` (no tick marks, no value label) |
| Slider min value | `0` |
| Slider max value | `100` |
| Slider default value | `50` |
| Right label widget | `wxStaticText`, label = `More`, left-aligned within its cell |
| Right label position within sub-row | left offset 70%, width 8%, vertically centered |
| Enabled state | Slider is enabled only when Banter Mode checkbox is checked; disabled (grayed) otherwise |

> **Implementation note:** Bind `wxEVT_CHECKBOX` on the Banter Mode checkbox. In the handler, call `banterSlider->Enable(event.IsChecked())` and `lessLabel->Enable(...)` and `moreLabel->Enable(...)`.

---

### 6.4 Mode Tab — Visual Summary

```
┌──────────────────────────────────────────────────────────┐
│  [✓] Direct Pilot Control        Map voice commands...   │
│  [✓] Pilot Semi-Automation       Execute multi-step...   │
│  [ ] Information Mode            Query aircraft state... │
│  [ ] Educational Mode            Step-by-step guidance.. │
│  [✓] Direct WSO/RIO Control      Voice manipulation...   │
│  [✓] WSO/RIO Task Automation     Autonomous targeting... │
│  [✓] Banter Mode                 Context-aware crew...   │
│         Less ──────●────────── More                      │
└──────────────────────────────────────────────────────────┘
```

---

## 7. Tab 3 — Sound

### 7.1 Purpose
Configure the microphone input device (ASR), speaker/headset output device (TTS), and their respective volume levels.

### 7.2 Layout Description

Two visually distinct groups, stacked vertically and horizontally centered. Each group is enclosed in a `wxStaticBoxSizer` (labeled box). Groups are separated by a vertical gap of ~4% of panel height.

- **Group 1 — Microphone:** Top group
- **Group 2 — Speaker / Headset:** Bottom group

Each group occupies approximately 40% of panel height and 70% of panel width, centered horizontally (left edge at 15%).

---

### 7.3 Group 1 — Microphone

| Property | Value |
|---|---|
| Widget | `wxStaticBoxSizer` with `wxStaticBox` label = `Microphone (Input)` |
| Group bottom-left | (15%, 48%) |
| Group size | (70% width, 40% height) |

#### Element M1 — Microphone Device Label
| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label | `Input Device:` |
| Font | Body |
| Position within group | left offset 5%, top offset from group top 20% of group height |
| Width | 30% of group width |
| Vertical align | Aligned with dropdown baseline |

#### Element M2 — Microphone Device Dropdown
| Property | Value |
|---|---|
| Widget | `wxChoice` |
| Contents | Populated at runtime via platform audio API enumeration |
| Default selection | System default input device |
| Position within group | left offset 37%, same vertical as M1 |
| Width | 58% of group width |

#### Element M3 — Microphone Volume Label
| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label | `Input Volume:` |
| Font | Body |
| Position within group | left offset 5%, top offset from group top 58% of group height |
| Width | 30% of group width |
| Vertical align | Aligned with slider baseline |

#### Element M4 — Microphone Volume Slider
| Property | Value |
|---|---|
| Widget | `wxSlider` |
| Style | `wxSL_HORIZONTAL` |
| Min | `0` |
| Max | `100` |
| Default | `80` |
| Position within group | left offset 37%, same vertical as M3 |
| Width | 45% of group width |

#### Element M5 — Microphone Volume Readout
| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label | Dynamically updated, e.g., `80%` |
| Font | Body |
| Position within group | left offset 84%, same vertical as M3 |
| Width | 11% of group width |
| Text alignment | `wxALIGN_RIGHT` |

> **Implementation note:** Bind `wxEVT_SLIDER` on M4. In handler, format value as `wxString::Format("%d%%", value)` and call `m5Label->SetLabel(...)`.

---

### 7.4 Group 2 — Speaker / Headset

| Property | Value |
|---|---|
| Widget | `wxStaticBoxSizer` with `wxStaticBox` label = `Speaker / Headset (Output)` |
| Group bottom-left | (15%, 4%) |
| Group size | (70% width, 40% height) |

#### Element S1 — Output Device Label
| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label | `Output Device:` |
| Font | Body |
| Position within group | left offset 5%, top offset from group top 20% of group height |
| Width | 30% of group width |
| Vertical align | Aligned with dropdown baseline |

#### Element S2 — Output Device Dropdown
| Property | Value |
|---|---|
| Widget | `wxChoice` |
| Contents | Populated at runtime via platform audio API enumeration |
| Default selection | System default output device |
| Position within group | left offset 37%, same vertical as S1 |
| Width | 58% of group width |

#### Element S3 — Output Volume Label
| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label | `Output Volume:` |
| Font | Body |
| Position within group | left offset 5%, top offset from group top 58% of group height |
| Width | 30% of group width |
| Vertical align | Aligned with slider baseline |

#### Element S4 — Output Volume Slider
| Property | Value |
|---|---|
| Widget | `wxSlider` |
| Style | `wxSL_HORIZONTAL` |
| Min | `0` |
| Max | `100` |
| Default | `80` |
| Position within group | left offset 37%, same vertical as S3 |
| Width | 45% of group width |

#### Element S5 — Output Volume Readout
| Property | Value |
|---|---|
| Widget | `wxStaticText` |
| Label | Dynamically updated, e.g., `80%` |
| Font | Body |
| Position within group | left offset 84%, same vertical as S3 |
| Width | 11% of group width |
| Text alignment | `wxALIGN_RIGHT` |

---

### 7.5 Sound Tab — Visual Summary

```
┌──────────────────────────────────────────────────────────┐
│  ┌─ Microphone (Input) ──────────────────────────────┐   │
│  │  Input Device:   [ System Default Mic        ▼ ]  │   │
│  │  Input Volume:   ──────────●──────────  80%       │   │
│  └───────────────────────────────────────────────────┘   │
│  ┌─ Speaker / Headset (Output) ──────────────────────┐   │
│  │  Output Device:  [ System Default Speaker    ▼ ]  │   │
│  │  Output Volume:  ──────────●──────────  80%       │   │
│  └───────────────────────────────────────────────────┘   │
└──────────────────────────────────────────────────────────┘
```

---

## 8. Color Palettes

Color theming is applied globally across all panels and the main frame. When the user selects a mode from the View menu, all `wxWindow` background and foreground colors must be updated and `Refresh()` called.

### 8.1 Light Mode Palette

| Role | Color Token | Hex Value | wxColour Constructor |
|---|---|---|---|
| Window / Panel Background | `COL_BACKGROUND` | `#FFFFFF` | `wxColour(255, 255, 255)` |
| Primary Text | `COL_TEXT_PRIMARY` | `#000000` | `wxColour(0, 0, 0)` |
| Secondary / Caption Text | `COL_TEXT_SECONDARY` | `#555555` | `wxColour(85, 85, 85)` |
| Static Box Border | `COL_BORDER` | `#000000` | `wxColour(0, 0, 0)` |
| Static Line | `COL_LINE` | `#AAAAAA` | `wxColour(170, 170, 170)` |
| Tab Control Background | `COL_TAB_BG` | `#F0F0F0` | `wxColour(240, 240, 240)` |
| Connected Light | `COL_LIGHT_ON` | `#00CC44` | `wxColour(0, 204, 68)` |
| Disconnected Light | `COL_LIGHT_OFF` | `#CC2200` | `wxColour(204, 34, 0)` |
| Disabled Text / Controls | `COL_DISABLED` | `#AAAAAA` | `wxColour(170, 170, 170)` |

### 8.2 Dark Mode Palette

| Role | Color Token | Hex Value | wxColour Constructor |
|---|---|---|---|
| Window / Panel Background | `COL_BACKGROUND` | `#1E1E1E` | `wxColour(30, 30, 30)` |
| Primary Text | `COL_TEXT_PRIMARY` | `#FFFFFF` | `wxColour(255, 255, 255)` |
| Secondary / Caption Text | `COL_TEXT_SECONDARY` | `#AAAAAA` | `wxColour(170, 170, 170)` |
| Static Box Border | `COL_BORDER` | `#FFFFFF` | `wxColour(255, 255, 255)` |
| Static Line | `COL_LINE` | `#555555` | `wxColour(85, 85, 85)` |
| Tab Control Background | `COL_TAB_BG` | `#2D2D2D` | `wxColour(45, 45, 45)` |
| Connected Light | `COL_LIGHT_ON` | `#00CC44` | `wxColour(0, 204, 68)` |
| Disconnected Light | `COL_LIGHT_OFF` | `#CC2200` | `wxColour(204, 34, 0)` |
| Disabled Text / Controls | `COL_DISABLED` | `#555555` | `wxColour(85, 85, 85)` |

> **Note:** The connection status light colors (`COL_LIGHT_ON` and `COL_LIGHT_OFF`) are identical in both modes. They are the only non-monochrome colors in the UI.

> **Implementation note:** On Windows, `wxNotebook` tab rendering may be controlled by the system visual style. Apply `SetBackgroundColour` to all direct child panels and override `OnEraseBackground` if needed to prevent system theme from overriding dark backgrounds on the tab control itself.

---

## 9. Typography & Fonts

All fonts use the system default font family (`wxSYS_DEFAULT_GUI_FONT` as base). Override point size and weight as below.

| Style Name | Usage | Point Size Multiplier | Weight | wxFont Construction |
|---|---|---|---|---|
| Section Header | Tab section titles (e.g., "DCS-BIOS Connection") | Base × 1.25 | `wxFONTWEIGHT_BOLD` | `font.SetPointSize(base * 1.25); font.SetWeight(wxFONTWEIGHT_BOLD)` |
| Sub-Header | Sub-section labels (e.g., "Active Aircraft Module") | Base × 1.1 | `wxFONTWEIGHT_NORMAL` | `font.SetPointSize(base * 1.1)` |
| Body | Default UI labels, checkbox labels, descriptions | Base × 1.0 | `wxFONTWEIGHT_NORMAL` | System default |
| Body Bold | Highlighted values (e.g., aircraft name) | Base × 1.0 | `wxFONTWEIGHT_BOLD` | `font.SetWeight(wxFONTWEIGHT_BOLD)` |
| Caption | Small informational text (e.g., UDP port) | Base × 0.85 | `wxFONTWEIGHT_NORMAL` | `font.SetPointSize(base * 0.85)` |

> **Implementation note:** Retrieve base point size at startup via `wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT).GetPointSize()`. Store as `int BASE_FONT_PT`. Apply multipliers rounding to nearest integer.

---

## 10. Responsive Sizing Rules

All element positions and sizes are defined as percentages of the Tab Content Area. On window resize, all elements must reflow. Use `wxSizer` for all layout — **do not use absolute pixel positioning**.

### Sizer Strategy

| Panel | Sizer Type | Notes |
|---|---|---|
| Main Frame | `wxBoxSizer(wxVERTICAL)` | Menu bar (auto), then `wxNotebook` with `wxEXPAND` |
| `wxNotebook` | Fills frame via `wxEXPAND` | |
| Connection Panel | `wxBoxSizer(wxVERTICAL)` + `wxALIGN_CENTER` | Add proportional spacers to center block vertically |
| Mode Panel | `wxBoxSizer(wxVERTICAL)` | Fixed proportion spacers between rows |
| Sound Panel | `wxBoxSizer(wxVERTICAL)` | Two `wxStaticBoxSizer` blocks with spacers |
| Banter sub-row | `wxBoxSizer(wxHORIZONTAL)` | `Less` label, slider (with `wxEXPAND`), `More` label |
| Mode rows | `wxBoxSizer(wxHORIZONTAL)` | Checkbox (fixed), description (proportional) |
| Sound device rows | `wxBoxSizer(wxHORIZONTAL)` | Label (fixed proportion), control (grows), readout (fixed) |

### Percentage-to-Sizer Mapping

Since wxWidgets sizers do not natively accept percentages, use `proportion` parameters:
- Width percentages: use `proportion` in horizontal sizers (e.g., 30% = proportion 30 out of total 100)
- Height percentages: use proportion in vertical sizers similarly
- Padding/margins: use `wxSizerFlags().Border(wxALL, n)` where `n` is a small pixel value (4–8px) that scales acceptably

### Minimum Sizes
Set minimum sizes on key controls to prevent collapse:
- Dropdowns (`wxChoice`): minimum width 120px
- Sliders: minimum width 100px
- Connection light panel: minimum 16×16px

---

## 11. wxWidgets Implementation Notes

### 11.1 Project Setup
- Use `wxWidgets 3.2` or later
- Enable `wxUSE_STATLINE`, `wxUSE_NOTEBOOK`, `wxUSE_SLIDER`, `wxUSE_CHOICE`, `wxUSE_CHECKBOX`
- On Windows: link against `wxmsw32u_core`, `wxmsw32u_base`, `wxmsw32u_adv`
- Set application manifest to require Windows 11 visual styles (include `wx/msw/wx.rc`)

### 11.2 Class Structure (Suggested)

```
DiscoApp           : wxApp
DiscoMainFrame     : wxFrame
  ├── DiscoConnectionPanel : wxPanel
  │     └── DiscoStatusLight : wxPanel (custom paint)
  ├── DiscoModePanel       : wxPanel
  └── DiscoSoundPanel      : wxPanel
```

### 11.3 Connection Status Light — Custom Paint

```cpp
class DiscoStatusLight : public wxPanel {
public:
    DiscoStatusLight(wxWindow* parent, wxWindowID id = wxID_ANY);
    void SetConnected(bool connected);
private:
    bool m_connected = false;
    void OnPaint(wxPaintEvent& evt);
    wxDECLARE_EVENT_TABLE();
};

void DiscoStatusLight::OnPaint(wxPaintEvent&) {
    wxPaintDC dc(this);
    wxSize sz = GetClientSize();
    int diameter = std::min(sz.x, sz.y) - 4;
    int x = (sz.x - diameter) / 2;
    int y = (sz.y - diameter) / 2;
    dc.SetBrush(wxBrush(m_connected ? wxColour(0,204,68) : wxColour(204,34,0)));
    dc.SetPen(wxPen(wxColour(100,100,100), 1));
    dc.DrawEllipse(x, y, diameter, diameter);
}
```

### 11.4 Theme Application

```cpp
void ApplyTheme(wxWindow* window, const DiscoTheme& theme) {
    window->SetBackgroundColour(theme.background);
    window->SetForegroundColour(theme.textPrimary);
    for (wxWindowList::Node* node = window->GetChildren().GetFirst();
         node; node = node->GetNext()) {
        ApplyTheme(node->GetData(), theme);
    }
    window->Refresh();
}
```

### 11.5 Audio Device Enumeration (Windows)

Use Windows Core Audio API (`MMDeviceAPI`) or PortAudio to enumerate devices. Populate `wxChoice` controls at panel construction time and on device change events (optional). On non-Windows platforms, fall back to listing WASAPI device names or use a stub.

### 11.6 Persistence

Store user preferences (theme, mode checkboxes, banter level, volume levels, selected devices) using `wxConfig`:
```cpp
wxConfig config("Disco", "DiscoFlightAssistant");
config.Write("/theme", m_darkMode ? "dark" : "light");
config.Write("/banter/level", m_banterSlider->GetValue());
// etc.
```
Load preferences in `DiscoMainFrame::OnInit()` and apply before the window is shown.

### 11.7 Window Style
```cpp
DiscoMainFrame::DiscoMainFrame()
    : wxFrame(nullptr, wxID_ANY, "Disco Flight Assistant",
              wxDefaultPosition, wxSize(640, 480),
              wxDEFAULT_FRAME_STYLE | wxCLIP_CHILDREN)
{
    SetMinSize(wxSize(480, 360));
    // ... setup menu bar, notebook, panels
}
```

---

*End of UI Specification — Disco Flight Assistant v1.0*
