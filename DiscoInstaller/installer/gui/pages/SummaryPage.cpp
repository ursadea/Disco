#include "SummaryPage.h"
#include "engine/InstallerConfig.h"
#include "../InstallerTheme.h"
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

SummaryPage::SummaryPage(wxWizard* parent, InstallerConfig& config)
    : wxWizardPageSimple(parent), m_config(config) {

    InstallerTheme::ApplyPageStyle(this);

    // Main sizer
    wxBoxSizer* mainSizer = new wxBoxSizer(wxVERTICAL);

    // Title
    wxStaticText* title = new wxStaticText(this, wxID_ANY, L"Ready to Install");
    title->SetFont(InstallerTheme::TitleFont());
    title->SetForegroundColour(InstallerTheme::SectionHeaderColor);
    mainSizer->Add(title, 0, wxALL, InstallerTheme::PagePadding);

    // Instructions
    wxStaticText* instructions = new wxStaticText(this, wxID_ANY,
        L"Review your selections before proceeding with the installation.");
    mainSizer->Add(instructions, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // Summary text control (read-only)
    m_summaryText = new wxTextCtrl(this, wxID_ANY, wxEmptyString,
        wxDefaultPosition, wxDefaultSize,
        wxTE_MULTILINE | wxTE_READONLY | wxTE_WORDWRAP);
    m_summaryText->SetFont(wxFont(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL));

    mainSizer->Add(m_summaryText, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // Note
    wxStaticText* note = new wxStaticText(this, wxID_ANY,
        L"Click Back to change any settings, or Next to begin installation.");
    mainSizer->Add(note, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    SetSizer(mainSizer);

    // Bind page shown event to update summary
    Bind(wxEVT_WIZARD_PAGE_SHOWN, &SummaryPage::OnPageShown, this);
}

void SummaryPage::OnPageShown(wxWizardEvent& evt) {
    UpdateSummary();
}

void SummaryPage::UpdateSummary() {
    wxString summary;

    // Installation directory
    summary += L"Installation Directory:\n";
    summary += L"  " + m_config.installPath + L"\n\n";

    // Installation type
    summary += L"Installation Type:\n";
    if (m_config.isUpgrade) {
        summary += L"  Upgrade from version " + m_config.existingInstallVersion + L"\n\n";
    } else {
        summary += L"  Fresh Installation\n\n";
    }

    // DCS Integration
    summary += L"DCS World Integration:\n";
    if (m_config.dcsInstances.empty()) {
        summary += L"  No DCS installation detected\n\n";
    } else {
        int selectedCount = 0;
        for (const auto& dcs : m_config.dcsInstances) {
            if (dcs.selected) {
                summary += L"  \u2713 " + dcs.name + L"\n";
                summary += L"    " + dcs.savedGamesPath + L"\n";
                selectedCount++;
            }
        }
        if (selectedCount == 0) {
            summary += L"  (None selected)\n";
        }
        summary += L"\n";
    }

    // Components
    summary += L"Components:\n";
    summary += L"  \u2713 Core Application\n";
    summary += L"  \u2713 Voice Engine\n";
    if (m_config.components.documentation) {
        summary += L"  \u2713 Documentation\n";
    }
    if (m_config.components.devTools) {
        summary += L"  \u2713 Developer Tools\n";
    }
    summary += L"\n";

    // Shortcuts
    summary += L"Shortcuts:\n";
    if (m_config.shortcuts.desktopShortcut) {
        summary += L"  \u2713 Desktop\n";
    }
    if (m_config.shortcuts.startMenuFolder) {
        summary += L"  \u2713 Start Menu\n";
    }
    if (m_config.shortcuts.quickLaunch) {
        summary += L"  \u2713 Quick Launch\n";
    }
    summary += L"\n";

    // Disk space
    uint64_t requiredMB = m_config.requiredDiskBytes / (1024 * 1024);
    uint64_t availableMB = m_config.availableDiskBytes / (1024 * 1024);
    summary += L"Disk Space:\n";
    summary += wxString::Format(L"  Required: %llu MB\n", requiredMB);
    summary += wxString::Format(L"  Available: %llu MB\n", availableMB);

    m_summaryText->SetValue(summary);
}
