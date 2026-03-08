#pragma once

#include <wx/wizard.h>

struct InstallerConfig;
class wxTextCtrl;

class SummaryPage : public wxWizardPageSimple {
public:
    SummaryPage(wxWizard* parent, InstallerConfig& config);

private:
    InstallerConfig& m_config;
    wxTextCtrl* m_summaryText;

    void OnPageShown(wxWizardEvent& evt);
    void UpdateSummary();
};
