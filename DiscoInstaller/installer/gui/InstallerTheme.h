#pragma once

#include <wx/wx.h>

// ============================================================================
// InstallerTheme - Visual constants for consistent branding
// ============================================================================

namespace InstallerTheme {
    // Colors
    extern const wxColour BannerBackground;
    extern const wxColour BannerText;
    extern const wxColour AccentColor;
    extern const wxColour PageBackground;
    extern const wxColour SectionHeaderColor;

    // Fonts
    wxFont TitleFont();
    wxFont SubtitleFont();
    wxFont BodyFont();

    // Sizes
    extern const wxSize  WizardSize;
    extern const int     BannerHeight;
    extern const int     PagePadding;

    // Applies consistent background and font to any panel
    void ApplyPageStyle(wxPanel* panel);
    void ApplyBannerStyle(wxPanel* bannerPanel, wxStaticText* title, wxStaticText* subtitle);
}
