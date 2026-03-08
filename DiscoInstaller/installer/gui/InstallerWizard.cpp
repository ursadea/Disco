#include "InstallerWizard.h"
#include "engine/InstallerConfig.h"
#include "logging/InstallLogger.h"
#include "logging/RollbackManager.h"
#include "pages/WelcomePage.h"
#include "pages/LicensePage.h"
#include "pages/InstallDirPage.h"
#include "pages/DCSConfigPage.h"
#include "pages/ComponentsPage.h"
#include "pages/SummaryPage.h"
#include "pages/ProgressPage.h"
#include "pages/CompletionPage.h"
#include "InstallerTheme.h"

InstallerWizard::InstallerWizard(wxWindow* parent, InstallerConfig& config,
                                  InstallLogger& logger, RollbackManager& rollback)
    : wxWizard(parent, wxID_ANY, L"Disco Flight Assistant Setup",
               wxNullBitmap, wxDefaultPosition, wxDEFAULT_DIALOG_STYLE),
      m_config(config), m_logger(logger), m_rollback(rollback) {

    // Set wizard size
    SetPageSize(InstallerTheme::WizardSize);

    // Create all pages
    m_welcomePage = new WelcomePage(this, m_config);
    m_licensePage = new LicensePage(this);
    m_installDirPage = new InstallDirPage(this, m_config);
    m_dcsConfigPage = new DCSConfigPage(this, m_config);
    m_componentsPage = new ComponentsPage(this, m_config);
    m_summaryPage = new SummaryPage(this, m_config);
    m_progressPage = new ProgressPage(this, m_config, m_logger, m_rollback);
    m_completionPage = new CompletionPage(this, m_config);

    // Build page chain
    BuildPageChain();

    // Bind events
    Bind(wxEVT_WIZARD_CANCEL, &InstallerWizard::OnWizardCancel, this);
    Bind(wxEVT_WIZARD_PAGE_CHANGING, &InstallerWizard::OnPageChanging, this);
}

wxWizardPage* InstallerWizard::GetFirstPage() const {
    return m_welcomePage;
}

void InstallerWizard::BuildPageChain() {
    // Chain pages together
    wxWizardPageSimple::Chain(m_welcomePage, m_licensePage);
    wxWizardPageSimple::Chain(m_licensePage, m_installDirPage);
    wxWizardPageSimple::Chain(m_installDirPage, m_dcsConfigPage);
    wxWizardPageSimple::Chain(m_dcsConfigPage, m_componentsPage);
    wxWizardPageSimple::Chain(m_componentsPage, m_summaryPage);
    wxWizardPageSimple::Chain(m_summaryPage, m_progressPage);
    wxWizardPageSimple::Chain(m_progressPage, m_completionPage);
}

void InstallerWizard::OnWizardCancel(wxWizardEvent& evt) {
    // Ask for confirmation
    int answer = wxMessageBox(
        L"Are you sure you want to cancel the installation?",
        L"Cancel Installation",
        wxYES_NO | wxICON_QUESTION, this);

    if (answer != wxYES) {
        evt.Veto(); // Don't cancel
    }
}

void InstallerWizard::OnPageChanging(wxWizardEvent& evt) {
    if (!evt.GetDirection()) {
        // Going back - always allow
        return;
    }

    wxWizardPage* current = evt.GetPage();

    // Validate specific pages before allowing forward navigation
    if (current == m_installDirPage) {
        if (!m_installDirPage->ValidateAndSave()) {
            evt.Veto();
        }
    }
    else if (current == m_dcsConfigPage) {
        m_dcsConfigPage->SaveSelections();
    }
    else if (current == m_componentsPage) {
        m_componentsPage->SaveSelections();
    }
}
