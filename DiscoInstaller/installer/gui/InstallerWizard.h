#pragma once

#include <wx/wizard.h>

// Forward declarations
struct InstallerConfig;
class InstallLogger;
class RollbackManager;
class WelcomePage;
class LicensePage;
class InstallDirPage;
class DCSConfigPage;
class ComponentsPage;
class SummaryPage;
class ProgressPage;
class CompletionPage;

// ============================================================================
// InstallerWizard - Container for all wizard pages
// ============================================================================

class InstallerWizard : public wxWizard {
public:
    InstallerWizard(wxWindow* parent, InstallerConfig& config,
                    InstallLogger& logger, RollbackManager& rollback);

    wxWizardPage* GetFirstPage() const;

private:
    // Page instances (owned by wizard)
    WelcomePage*     m_welcomePage;
    LicensePage*     m_licensePage;
    InstallDirPage*  m_installDirPage;
    DCSConfigPage*   m_dcsConfigPage;
    ComponentsPage*  m_componentsPage;
    SummaryPage*     m_summaryPage;
    ProgressPage*    m_progressPage;
    CompletionPage*  m_completionPage;

    InstallerConfig&  m_config;
    InstallLogger&    m_logger;
    RollbackManager&  m_rollback;

    void BuildPageChain();
    void OnWizardCancel(wxWizardEvent& evt);
    void OnPageChanging(wxWizardEvent& evt);
};
