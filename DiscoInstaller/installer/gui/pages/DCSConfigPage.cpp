#include "DCSConfigPage.h"
#include "engine/InstallerConfig.h"
#include "../InstallerTheme.h"
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/checkbox.h>
#include <wx/statbox.h>

DCSConfigPage::DCSConfigPage(wxWizard* parent, InstallerConfig& config)
    : wxWizardPageSimple(parent), m_config(config) {

    InstallerTheme::ApplyPageStyle(this);

    // Main sizer
    wxBoxSizer* mainSizer = new wxBoxSizer(wxVERTICAL);

    // Title
    wxStaticText* title = new wxStaticText(this, wxID_ANY, L"DCS World Integration");
    title->SetFont(InstallerTheme::TitleFont());
    title->SetForegroundColour(InstallerTheme::SectionHeaderColor);
    mainSizer->Add(title, 0, wxALL, InstallerTheme::PagePadding);

    // Instructions
    wxStaticText* instructions = new wxStaticText(this, wxID_ANY,
        L"Configure how Disco connects to DCS World.");
    mainSizer->Add(instructions, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    if (m_config.dcsInstances.empty()) {
        // No DCS found
        wxStaticBoxSizer* noDCSBox = new wxStaticBoxSizer(wxVERTICAL, this, L"No DCS Installation Detected");

        wxStaticText* noDCSText = new wxStaticText(this, wxID_ANY,
            L"⚠ No DCS World installation was detected.\n\n"
            L"You can still install Disco Flight Assistant and configure\n"
            L"DCS integration manually later by editing Export.lua in:\n"
            L"[Saved Games]\\DCS\\Scripts\\Export.lua");
        noDCSText->Wrap(600);

        noDCSBox->Add(noDCSText, 0, wxALL, 10);
        mainSizer->Add(noDCSBox, 0, wxEXPAND | wxALL, InstallerTheme::PagePadding);
    } else {
        // DCS instances found
        wxStaticBoxSizer* dcsBox = new wxStaticBoxSizer(wxVERTICAL, this, L"Detected DCS Installations");

        // Create checkboxes for each DCS instance
        for (size_t i = 0; i < m_config.dcsInstances.size(); ++i) {
            auto& dcs = m_config.dcsInstances[i];

            wxCheckBox* checkbox = new wxCheckBox(this, wxID_ANY, dcs.name);
            checkbox->SetValue(true); // Default checked; dcs.selected is committed only in SaveSelections()

            // Store checkbox for later retrieval
            m_dcsCheckboxes.push_back(checkbox);

            dcsBox->Add(checkbox, 0, wxALL, 5);

            // Add details
            wxStaticText* details = new wxStaticText(this, wxID_ANY,
                L"   Install: " + dcs.installPath + L"\n"
                L"   Saved Games: " + dcs.savedGamesPath);
            details->SetFont(wxFont(8, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL));
            dcsBox->Add(details, 0, wxLEFT | wxRIGHT | wxBOTTOM, 15);
        }

        mainSizer->Add(dcsBox, 1, wxEXPAND | wxALL, InstallerTheme::PagePadding);

        // Integration note
        wxStaticText* note = new wxStaticText(this, wxID_ANY,
            L"Note: Export.lua will be backed up before modification.");
        note->SetForegroundColour(wxColour(100, 100, 100));
        mainSizer->Add(note, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);
    }

    SetSizer(mainSizer);
}

void DCSConfigPage::SaveSelections() {
    // Update config based on checkbox states
    for (size_t i = 0; i < m_dcsCheckboxes.size() && i < m_config.dcsInstances.size(); ++i) {
        m_config.dcsInstances[i].selected = m_dcsCheckboxes[i]->GetValue();
    }
}
