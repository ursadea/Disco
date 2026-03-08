#pragma once

#include <wx/wizard.h>
#include <vector>

struct InstallerConfig;
class wxCheckBox;

class DCSConfigPage : public wxWizardPageSimple {
public:
    DCSConfigPage(wxWizard* parent, InstallerConfig& config);

    void SaveSelections();

private:
    InstallerConfig& m_config;
    std::vector<wxCheckBox*> m_dcsCheckboxes;
};
