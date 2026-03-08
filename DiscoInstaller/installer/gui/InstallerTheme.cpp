#include "InstallerTheme.h"

namespace InstallerTheme {
    const wxColour BannerBackground  = wxColour(30, 40, 60);
    const wxColour BannerText        = wxColour(255, 255, 255);
    const wxColour AccentColor       = wxColour(0, 120, 215);
    const wxColour PageBackground    = wxColour(255, 255, 255);
    const wxColour SectionHeaderColor= wxColour(30, 40, 60);

    const wxSize  WizardSize    = wxSize(700, 500);
    const int     BannerHeight  = 60;
    const int     PagePadding   = 20;

    wxFont TitleFont() {
        return wxFont(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
    }

    wxFont SubtitleFont() {
        return wxFont(10, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
    }

    wxFont BodyFont() {
        return wxFont(9, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
    }

    void ApplyPageStyle(wxPanel* panel) {
        if (panel) {
            panel->SetBackgroundColour(PageBackground);
            panel->SetFont(BodyFont());
        }
    }

    void ApplyBannerStyle(wxPanel* bannerPanel, wxStaticText* title, wxStaticText* subtitle) {
        if (bannerPanel) {
            bannerPanel->SetBackgroundColour(BannerBackground);
        }
        if (title) {
            title->SetForegroundColour(BannerText);
            title->SetFont(TitleFont());
        }
        if (subtitle) {
            subtitle->SetForegroundColour(BannerText);
            subtitle->SetFont(SubtitleFont());
        }
    }
}
