#pragma once

#include <wx/wx.h>
#include <cmath>

// =============================================================================
//  disco_theme.h
//
//  Light and Dark color palettes (UI Specification §8) and a recursive
//  helper that applies a theme to a wxWindow and all its descendants.
//  Font helper factories (UI Specification §9) are also defined here.
// =============================================================================

namespace disco {

// -----------------------------------------------------------------------------
//  DiscoTheme — holds all per-role colors for one palette
// -----------------------------------------------------------------------------
struct DiscoTheme {
    wxColour background;
    wxColour textPrimary;
    wxColour textSecondary;
    wxColour border;
    wxColour line;
    wxColour tabBg;
    wxColour textboxBg;
    wxColour textDCS;
    wxColour lightOn;
    wxColour lightOff;
    wxColour disabled;
    bool     isDark = false;
};

// -----------------------------------------------------------------------------
//  Palette factories (§8.1 and §8.2)
// -----------------------------------------------------------------------------
inline DiscoTheme MakeLightTheme() {
    DiscoTheme t;
    t.background    = wxColour(255, 255, 255);
    t.textPrimary   = wxColour(0,   0,   0);
    t.textSecondary = wxColour(85,  85,  85);
    t.border        = wxColour(0,   0,   0);
    t.line          = wxColour(170, 170, 170);
    t.tabBg         = wxColour(240, 240, 240);
    t.textboxBg     = wxColour(245, 245, 245);
    t.textDCS       = wxColour(0,   51,  153);
    t.lightOn       = wxColour(0,   204, 68);
    t.lightOff      = wxColour(204, 34,  0);
    t.disabled      = wxColour(170, 170, 170);
    t.isDark        = false;
    return t;
}

inline DiscoTheme MakeDarkTheme() {
    DiscoTheme t;
    t.background    = wxColour(30,  30,  30);
    t.textPrimary   = wxColour(255, 255, 255);
    t.textSecondary = wxColour(170, 170, 170);
    t.border        = wxColour(255, 255, 255);
    t.line          = wxColour(85,  85,  85);
    t.tabBg         = wxColour(45,  45,  45);
    t.textboxBg     = wxColour(20,  20,  20);
    t.textDCS       = wxColour(102, 170, 255);
    t.lightOn       = wxColour(0,   204, 68);
    t.lightOff      = wxColour(204, 34,  0);
    t.disabled      = wxColour(85,  85,  85);
    t.isDark        = true;
    return t;
}

// -----------------------------------------------------------------------------
//  ApplyTheme — recursively sets background/foreground on a window tree (§11.4)
//  Call Update() on the top-level frame after this to flush all redraws.
// -----------------------------------------------------------------------------
inline void ApplyTheme(wxWindow* window, const DiscoTheme& theme) {
    window->SetBackgroundColour(theme.background);
    window->SetForegroundColour(theme.textPrimary);
    for (wxWindowList::Node* node = window->GetChildren().GetFirst();
         node; node = node->GetNext()) {
        ApplyTheme(node->GetData(), theme);
    }
    window->Refresh();
}

// =============================================================================
//  Font helpers (UI Specification §9)
//
//  All fonts derive from wxSYS_DEFAULT_GUI_FONT with point size / weight
//  overrides. Retrieve the base size once at startup; helpers round to int.
// =============================================================================

inline int GetBaseFontPt() {
    return wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT).GetPointSize();
}

/// Bold, 1.25× — for tab section titles (e.g. "DCS-BIOS Connection")
inline wxFont MakeSectionHeaderFont() {
    wxFont f = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
    f.SetPointSize(static_cast<int>(std::round(GetBaseFontPt() * 1.25)));
    f.SetWeight(wxFONTWEIGHT_BOLD);
    return f;
}

/// Normal weight, 1.1× — for sub-section labels (e.g. "Active Aircraft Module")
inline wxFont MakeSubHeaderFont() {
    wxFont f = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
    f.SetPointSize(static_cast<int>(std::round(GetBaseFontPt() * 1.1)));
    return f;
}

/// Bold, 1.0× — for highlighted values (e.g. aircraft name)
inline wxFont MakeBodyBoldFont() {
    wxFont f = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
    f.SetWeight(wxFONTWEIGHT_BOLD);
    return f;
}

/// Normal weight, 0.85× — for small informational text (e.g. UDP port)
inline wxFont MakeCaptionFont() {
    wxFont f = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
    f.SetPointSize(static_cast<int>(std::round(GetBaseFontPt() * 0.85)));
    return f;
}

} // namespace disco
