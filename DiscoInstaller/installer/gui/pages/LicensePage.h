#pragma once

#include <wx/wizard.h>

class wxRadioButton;

class LicensePage : public wxWizardPageSimple {
public:
    LicensePage(wxWizard* parent);

private:
    wxRadioButton* m_acceptRadio;
    wxRadioButton* m_declineRadio;

    void OnPageShown(wxWizardEvent& evt);
    void OnRadioButton(wxCommandEvent& evt);
    void UpdateNextButton();
};
