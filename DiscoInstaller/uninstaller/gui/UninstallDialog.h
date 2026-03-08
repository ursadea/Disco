#pragma once

#include <wx/dialog.h>
#include <string>
#include "../engine/UninstallEngine.h"

// Forward declarations
class UninstallEngine;
class wxRadioButton;
class wxStaticText;
class wxButton;

// ============================================================================
// UninstallDialog - Main dialog for uninstaller options
// ============================================================================

class UninstallDialog : public wxDialog {
public:
    UninstallDialog(wxWindow* parent, const std::wstring& logPath);

private:
    std::wstring  m_logPath;
    wxRadioButton* m_completeRadio;
    wxRadioButton* m_keepDataRadio;
    wxRadioButton* m_dcsOnlyRadio;
    wxStaticText*  m_versionLabel;
    wxStaticText*  m_locationLabel;
    wxButton*      m_uninstallBtn;
    wxButton*      m_cancelBtn;

    void OnUninstall(wxCommandEvent& evt);
    void OnCancel(wxCommandEvent& evt);
    void LoadInstalledInfo();
};
