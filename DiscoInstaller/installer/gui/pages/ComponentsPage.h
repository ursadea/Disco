#pragma once

#include <wx/wizard.h>

struct InstallerConfig;
class wxCheckBox;
class wxStaticText;

class ComponentsPage : public wxWizardPageSimple {
public:
    ComponentsPage(wxWizard* parent, InstallerConfig& config);

    void SaveSelections();

private:
    InstallerConfig& m_config;

    // Component checkboxes
    wxCheckBox* m_coreCheckbox;
    wxCheckBox* m_voiceCheckbox;
    wxCheckBox* m_docsCheckbox;
    wxCheckBox* m_devToolsCheckbox;

    // Shortcut checkboxes
    wxCheckBox* m_desktopCheckbox;
    wxCheckBox* m_startMenuCheckbox;
    wxCheckBox* m_quickLaunchCheckbox;

    wxStaticText* m_sizeLabel;

    void OnComponentChanged(wxCommandEvent& evt);
    void UpdateSizeLabel();
};
