#pragma once

#include <wx/wizard.h>

struct InstallerConfig;
class wxTextCtrl;
class wxStaticText;

class InstallDirPage : public wxWizardPageSimple {
public:
    InstallDirPage(wxWizard* parent, InstallerConfig& config);

    bool ValidateAndSave();

private:
    InstallerConfig& m_config;
    wxTextCtrl* m_pathCtrl;
    wxStaticText* m_spaceAvailLabel;
    wxStaticText* m_warningLabel;

    void OnBrowse(wxCommandEvent& evt);
    void ValidatePath(const wxString& path);
    void UpdateNextButton(bool enabled);
};
