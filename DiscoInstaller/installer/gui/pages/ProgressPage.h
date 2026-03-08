#pragma once

#include <wx/wizard.h>
#include <thread>
#include <memory>

struct InstallerConfig;
class InstallLogger;
class RollbackManager;
class InstallEngine;
class wxGauge;
class wxStaticText;
class wxTextCtrl;
class wxButton;

class ProgressPage : public wxWizardPageSimple {
public:
    ProgressPage(wxWizard* parent, InstallerConfig& config,
                 InstallLogger& logger, RollbackManager& rollback);
    ~ProgressPage();

    void OnPageShown(wxWizardEvent& evt);

private:
    wxGauge*      m_gauge;
    wxStaticText* m_statusText;
    wxTextCtrl*   m_logOutput;
    wxButton*     m_cancelBtn;

    InstallerConfig&  m_config;
    InstallLogger&    m_logger;
    RollbackManager&  m_rollback;

    std::unique_ptr<InstallEngine> m_engine;
    std::thread m_workerThread;

    bool m_installComplete;
    bool m_installSuccess;

    void StartInstallation();
    void OnProgress(int percent, const wxString& msg);
    void OnInstallComplete(bool success);
    void OnInstallFailed(const wxString& errorMsg);
    void OnCancel(wxCommandEvent& evt);
    void OnPageChanging(wxWizardEvent& evt);
};
