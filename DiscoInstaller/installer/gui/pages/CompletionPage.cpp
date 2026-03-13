#include "CompletionPage.h"
#include "engine/InstallerConfig.h"
#include "../InstallerTheme.h"
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/checkbox.h>

CompletionPage::CompletionPage(wxWizard* parent, InstallerConfig& config)
    : wxWizardPageSimple(parent), m_config(config), m_success(false) {

    InstallerTheme::ApplyPageStyle(this);

    // Main sizer
    wxBoxSizer* mainSizer = new wxBoxSizer(wxVERTICAL);

    // Title (will be updated based on success/failure)
    m_titleText = new wxStaticText(this, wxID_ANY, L"Installation Complete");
    m_titleText->SetFont(InstallerTheme::TitleFont());
    m_titleText->SetForegroundColour(InstallerTheme::SectionHeaderColor);
    mainSizer->Add(m_titleText, 0, wxALL, InstallerTheme::PagePadding);

    // Status message (will be updated)
    m_statusText = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_statusText->Wrap(600);
    mainSizer->Add(m_statusText, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // Additional message
    m_additionalText = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_additionalText->Wrap(600);
    mainSizer->Add(m_additionalText, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // Launch application checkbox
    m_launchCheckbox = new wxCheckBox(this, wxID_ANY, L"Launch Disco Flight Assistant now");
    m_launchCheckbox->SetValue(true);
    mainSizer->Add(m_launchCheckbox, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // Keep config in sync whenever the user toggles the checkbox
    m_launchCheckbox->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
        m_config.launchApplication = m_launchCheckbox->GetValue();
    });

    mainSizer->AddStretchSpacer();

    // Final instructions
    m_instructionsText = new wxStaticText(this, wxID_ANY, L"Click Finish to exit Setup.");
    mainSizer->Add(m_instructionsText, 0, wxALL, InstallerTheme::PagePadding);

    SetSizer(mainSizer);

    // Bind page shown event
    Bind(wxEVT_WIZARD_PAGE_SHOWN, &CompletionPage::OnPageShown, this);
}

void CompletionPage::SetSuccess(bool success, const wxString& message) {
    m_success = success;
    m_message = message;
}

void CompletionPage::OnPageShown(wxWizardEvent& evt) {
    UpdateContent();
}

void CompletionPage::UpdateContent() {
    if (m_config.installationComplete && !m_config.rollbackPerformed) {
        // Successful installation
        m_titleText->SetLabel(L"Installation Complete");
        m_titleText->SetForegroundColour(wxColour(0, 128, 0)); // Green

        m_statusText->SetLabel(
            L"Disco Flight Assistant has been successfully installed on your computer!");

        wxString additional;
        additional += L"Installation location: " + m_config.installPath + L"\n";

        // Show DCS integration status
        int dcsCount = 0;
        for (const auto& dcs : m_config.dcsInstances) {
            if (dcs.selected) {
                dcsCount++;
            }
        }

        if (dcsCount > 0) {
            additional += wxString::Format(L"\nIntegrated with %d DCS installation(s):\n", dcsCount);
            for (const auto& dcs : m_config.dcsInstances) {
                if (dcs.selected) {
                    additional += L"  \u2022 " + dcs.name + L"\n";
                }
            }
        }

        m_additionalText->SetLabel(additional);
        m_launchCheckbox->Show();
        m_config.launchApplication = m_launchCheckbox->GetValue();

        // Change Finish button text
        wxWindow* finishBtn = GetParent()->FindWindow(wxID_FORWARD);
        if (finishBtn) {
            finishBtn->SetLabel(L"Finish");
        }

    } else {
        // Failed installation or rollback
        m_titleText->SetLabel(L"Installation Failed");
        m_titleText->SetForegroundColour(*wxRED);

        if (m_config.rollbackPerformed) {
            m_statusText->SetLabel(
                L"The installation encountered an error and was rolled back.\n"
                L"Your system has been restored to its previous state.");
        } else {
            m_statusText->SetLabel(
                L"The installation was cancelled or failed to complete.");
        }

        m_additionalText->SetLabel(
            L"Please check the installation log for details.\n"
            L"If the problem persists, please contact support.");

        m_launchCheckbox->Hide();
        m_instructionsText->SetLabel(L"Click Finish to exit Setup.");
    }

    Layout();
}

bool CompletionPage::ShouldLaunchApplication() const {
    return m_success && m_launchCheckbox->IsShown() && m_launchCheckbox->GetValue();
}
