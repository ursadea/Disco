#include "ComponentsPage.h"
#include "engine/InstallerConfig.h"
#include "../InstallerTheme.h"
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/checkbox.h>
#include <wx/statbox.h>

ComponentsPage::ComponentsPage(wxWizard* parent, InstallerConfig& config)
    : wxWizardPageSimple(parent), m_config(config) {

    InstallerTheme::ApplyPageStyle(this);

    // Main sizer
    wxBoxSizer* mainSizer = new wxBoxSizer(wxVERTICAL);

    // Title
    wxStaticText* title = new wxStaticText(this, wxID_ANY, L"Select Components");
    title->SetFont(InstallerTheme::TitleFont());
    title->SetForegroundColour(InstallerTheme::SectionHeaderColor);
    mainSizer->Add(title, 0, wxALL, InstallerTheme::PagePadding);

    // Instructions
    wxStaticText* instructions = new wxStaticText(this, wxID_ANY,
        L"Choose which components to install.");
    mainSizer->Add(instructions, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // Components group
    wxStaticBoxSizer* componentsSizer = new wxStaticBoxSizer(wxVERTICAL, this, L"Components");

    // Core application (required - disabled)
    m_coreCheckbox = new wxCheckBox(this, wxID_ANY, L"Core Application (required)");
    m_coreCheckbox->SetValue(true);
    m_coreCheckbox->Enable(false);
    componentsSizer->Add(m_coreCheckbox, 0, wxALL, 5);

    // Voice engine (required - disabled)
    m_voiceCheckbox = new wxCheckBox(this, wxID_ANY, L"Voice Engine (required)");
    m_voiceCheckbox->SetValue(true);
    m_voiceCheckbox->Enable(false);
    componentsSizer->Add(m_voiceCheckbox, 0, wxALL, 5);

    // Documentation (optional)
    m_docsCheckbox = new wxCheckBox(this, wxID_ANY, L"Documentation");
    m_docsCheckbox->SetValue(m_config.components.documentation);
    componentsSizer->Add(m_docsCheckbox, 0, wxALL, 5);

    // Dev tools (optional)
    m_devToolsCheckbox = new wxCheckBox(this, wxID_ANY, L"Developer Tools");
    m_devToolsCheckbox->SetValue(m_config.components.devTools);
    componentsSizer->Add(m_devToolsCheckbox, 0, wxALL, 5);

    mainSizer->Add(componentsSizer, 0, wxEXPAND | wxALL, InstallerTheme::PagePadding);

    // Shortcuts group
    wxStaticBoxSizer* shortcutsSizer = new wxStaticBoxSizer(wxVERTICAL, this, L"Shortcuts");

    m_desktopCheckbox = new wxCheckBox(this, wxID_ANY, L"Create Desktop shortcut");
    m_desktopCheckbox->SetValue(m_config.shortcuts.desktopShortcut);
    shortcutsSizer->Add(m_desktopCheckbox, 0, wxALL, 5);

    m_startMenuCheckbox = new wxCheckBox(this, wxID_ANY, L"Create Start Menu folder");
    m_startMenuCheckbox->SetValue(m_config.shortcuts.startMenuFolder);
    shortcutsSizer->Add(m_startMenuCheckbox, 0, wxALL, 5);

    m_quickLaunchCheckbox = new wxCheckBox(this, wxID_ANY, L"Add to Quick Launch bar");
    m_quickLaunchCheckbox->SetValue(m_config.shortcuts.quickLaunch);
    shortcutsSizer->Add(m_quickLaunchCheckbox, 0, wxALL, 5);

    mainSizer->Add(shortcutsSizer, 0, wxEXPAND | wxALL, InstallerTheme::PagePadding);

    // Size label
    m_sizeLabel = new wxStaticText(this, wxID_ANY, L"");
    mainSizer->Add(m_sizeLabel, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // Bind change events
    m_docsCheckbox->Bind(wxEVT_CHECKBOX, &ComponentsPage::OnComponentChanged, this);
    m_devToolsCheckbox->Bind(wxEVT_CHECKBOX, &ComponentsPage::OnComponentChanged, this);

    mainSizer->AddStretchSpacer();

    SetSizer(mainSizer);

    // Initial size calculation
    UpdateSizeLabel();
}

void ComponentsPage::SaveSelections() {
    m_config.components.coreApp = true; // Always true
    m_config.components.voiceEngine = true; // Always true
    m_config.components.documentation = m_docsCheckbox->GetValue();
    m_config.components.devTools = m_devToolsCheckbox->GetValue();

    m_config.shortcuts.desktopShortcut = m_desktopCheckbox->GetValue();
    m_config.shortcuts.startMenuFolder = m_startMenuCheckbox->GetValue();
    m_config.shortcuts.quickLaunch = m_quickLaunchCheckbox->GetValue();
}

void ComponentsPage::OnComponentChanged(wxCommandEvent& evt) {
    UpdateSizeLabel();
}

void ComponentsPage::UpdateSizeLabel() {
    uint64_t totalSize = m_config.requiredDiskBytes; // Base size (core + voice)

    // Add documentation size if selected
    if (m_docsCheckbox->GetValue()) {
        totalSize += 10 * 1024 * 1024; // ~10 MB for docs
    }

    // Add dev tools size if selected
    if (m_devToolsCheckbox->GetValue()) {
        totalSize += 50 * 1024 * 1024; // ~50 MB for dev tools
    }

    uint64_t sizeMB = totalSize / (1024 * 1024);
    m_sizeLabel->SetLabel(wxString::Format(L"Selected size: %llu MB", sizeMB));
}
