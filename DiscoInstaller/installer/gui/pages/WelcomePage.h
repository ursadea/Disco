#pragma once

#include <wx/wizard.h>

struct InstallerConfig;

class WelcomePage : public wxWizardPageSimple {
public:
    WelcomePage(wxWizard* parent, InstallerConfig& config);

private:
    InstallerConfig& m_config;

    void OnPageShown(wxWizardEvent& evt);
};
