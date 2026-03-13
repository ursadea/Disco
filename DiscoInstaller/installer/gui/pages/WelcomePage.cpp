#include "WelcomePage.h"
#include "engine/InstallerConfig.h"
#include "../InstallerTheme.h"
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/statbox.h>

WelcomePage::WelcomePage(wxWizard* parent, InstallerConfig& config)
    : wxWizardPageSimple(parent), m_config(config) {

    InstallerTheme::ApplyPageStyle(this);

    // Main sizer
    wxBoxSizer* mainSizer = new wxBoxSizer(wxVERTICAL);

    // Title
    wxStaticText* title = new wxStaticText(this, wxID_ANY, 
        L"Welcome to Disco Flight Assistant Setup");
    title->SetFont(InstallerTheme::TitleFont());
    title->SetForegroundColour(InstallerTheme::SectionHeaderColor);
    mainSizer->Add(title, 0, wxALL, InstallerTheme::PagePadding);

    // Version
    wxStaticText* version = new wxStaticText(this, wxID_ANY, L"Version 1.0.0");
    mainSizer->Add(version, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // Description
    wxStaticText* desc = new wxStaticText(this, wxID_ANY,
        L"This wizard will install Disco Flight Assistant on your computer.\n\n"
        L"Disco Flight Assistant is a voice-controlled AI copilot for DCS World, "
        L"providing intelligent assistance, checklist management, and enhanced situational awareness.");
    desc->Wrap(650);
    mainSizer->Add(desc, 0, wxALL, InstallerTheme::PagePadding);

    // Upgrade notice (if applicable)
    if (m_config.existingInstallFound) {
        wxStaticBoxSizer* upgradeSizer = new wxStaticBoxSizer(wxVERTICAL, this, L"Upgrade Notice");
        wxPanel* upgradePanel = new wxPanel(this);
        upgradePanel->SetBackgroundColour(wxColour(255, 255, 200)); // Light yellow

        wxBoxSizer* upgradePanelSizer = new wxBoxSizer(wxVERTICAL);

        wxStaticText* upgradeText = new wxStaticText(upgradePanel, wxID_ANY,
            L"An existing installation was found:\n"
            L"Version: " + m_config.existingInstallVersion + L"\n"
            L"Location: " + m_config.existingInstallPath + L"\n\n"
            L"This installation will upgrade your existing version.");
        upgradeText->Wrap(600);
        upgradePanelSizer->Add(upgradeText, 0, wxALL, 10);

        upgradePanel->SetSizer(upgradePanelSizer);
        upgradeSizer->Add(upgradePanel, 1, wxEXPAND);

        mainSizer->Add(upgradeSizer, 0, wxEXPAND | wxALL, InstallerTheme::PagePadding);
    }

    mainSizer->AddStretchSpacer();

    // Instructions
    wxStaticText* instructions = new wxStaticText(this, wxID_ANY,
        L"Click Next to continue or Cancel to exit setup.");
    mainSizer->Add(instructions, 0, wxALL, InstallerTheme::PagePadding);

    SetSizer(mainSizer);

    Bind(wxEVT_WIZARD_PAGE_SHOWN, &WelcomePage::OnPageShown, this);
}

void WelcomePage::OnPageShown(wxWizardEvent& evt) {
    // Ensure Next is enabled when this page is visible — a previous page
    // (e.g. LicensePage with "decline" selected) may have left it disabled.
    wxWindow* nextBtn = GetParent()->FindWindow(wxID_FORWARD);
    if (nextBtn) nextBtn->Enable(true);
}
