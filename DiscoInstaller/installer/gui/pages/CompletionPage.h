#pragma once

#include <wx/wizard.h>

struct InstallerConfig;
class wxCheckBox;
class wxStaticText;

class CompletionPage : public wxWizardPageSimple {
public:
    CompletionPage(wxWizard* parent, InstallerConfig& config);

    void SetSuccess(bool success, const wxString& message = wxEmptyString);
    bool ShouldLaunchApplication() const;

private:
    InstallerConfig& m_config;
    bool m_success;
    wxString m_message;

    wxStaticText* m_titleText;
    wxStaticText* m_statusText;
    wxStaticText* m_additionalText;
    wxStaticText* m_instructionsText;
    wxCheckBox* m_launchCheckbox;

    void OnPageShown(wxWizardEvent& evt);
    void UpdateContent();
};
