#include "ProgressPage.h"
#include "engine/InstallerConfig.h"
#include "engine/InstallEngine.h"
#include "logging/InstallLogger.h"
#include "logging/RollbackManager.h"
#include "../InstallerTheme.h"
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/gauge.h>
#include <wx/textctrl.h>
#include <wx/button.h>

ProgressPage::ProgressPage(wxWizard* parent, InstallerConfig& config,
                           InstallLogger& logger, RollbackManager& rollback)
    : wxWizardPageSimple(parent), m_config(config), m_logger(logger), m_rollback(rollback),
      m_installComplete(false), m_installSuccess(false) {

    InstallerTheme::ApplyPageStyle(this);

    // Main sizer
    wxBoxSizer* mainSizer = new wxBoxSizer(wxVERTICAL);

    // Title
    wxStaticText* title = new wxStaticText(this, wxID_ANY, L"Installing Disco Flight Assistant");
    title->SetFont(InstallerTheme::TitleFont());
    title->SetForegroundColour(InstallerTheme::SectionHeaderColor);
    mainSizer->Add(title, 0, wxALL, InstallerTheme::PagePadding);

    // Progress gauge
    m_gauge = new wxGauge(this, wxID_ANY, 100);
    mainSizer->Add(m_gauge, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // Status text
    m_statusText = new wxStaticText(this, wxID_ANY, L"Preparing installation...");
    mainSizer->Add(m_statusText, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // Log output
    m_logOutput = new wxTextCtrl(this, wxID_ANY, wxEmptyString,
        wxDefaultPosition, wxDefaultSize,
        wxTE_MULTILINE | wxTE_READONLY | wxTE_WORDWRAP);
    m_logOutput->SetFont(wxFont(8, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL));
    mainSizer->Add(m_logOutput, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // Cancel button
    m_cancelBtn = new wxButton(this, wxID_ANY, L"Cancel");
    m_cancelBtn->Bind(wxEVT_BUTTON, &ProgressPage::OnCancel, this);
    mainSizer->Add(m_cancelBtn, 0, wxALIGN_RIGHT | wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    SetSizer(mainSizer);

    // Bind page shown event
    Bind(wxEVT_WIZARD_PAGE_SHOWN, &ProgressPage::OnPageShown, this);
    Bind(wxEVT_WIZARD_PAGE_CHANGING, &ProgressPage::OnPageChanging, this);
}

ProgressPage::~ProgressPage() {
    // Wait for worker thread if still running
    if (m_workerThread.joinable()) {
        if (m_engine) {
            m_engine->RequestCancel();
        }
        m_workerThread.join();
    }
}

void ProgressPage::OnPageShown(wxWizardEvent& evt) {
    // Start installation when page is shown
    StartInstallation();
}

void ProgressPage::OnPageChanging(wxWizardEvent& evt) {
    if (!evt.GetDirection()) {
        // Going back - not allowed from this page
        evt.Veto();
        return;
    }

    // Going forward - only allow if installation is complete
    if (!m_installComplete) {
        evt.Veto();
    }
}

void ProgressPage::StartInstallation() {
    // Disable back/next buttons
    wxWindow* backBtn = GetParent()->FindWindow(wxID_BACKWARD);
    wxWindow* nextBtn = GetParent()->FindWindow(wxID_FORWARD);
    if (backBtn) backBtn->Enable(false);
    if (nextBtn) nextBtn->Enable(false);

    // Create engine
    m_engine = std::make_unique<InstallEngine>(m_config, m_logger, m_rollback);

    // Set progress callback
    m_engine->SetProgressCallback([this](int percent, const std::wstring& statusMsg) {
        // Use CallAfter to update GUI from worker thread
        wxString wxMsg(statusMsg);
        CallAfter([this, percent, wxMsg]() {
            OnProgress(percent, wxMsg);
        });
    });

    // Start worker thread
    m_workerThread = std::thread([this]() {
        // COM must be initialized on every thread that creates COM objects.
        // ShortcutManager uses IShellLink (COM); without this the shortcut
        // calls will fail with misleading error codes (298, 1008, etc.).
        // Use a RAII guard so CoUninitialize is called on every exit path,
        // including the early-return branches below.
        struct ComGuard {
            bool initialized;
            explicit ComGuard(HRESULT hr) : initialized(SUCCEEDED(hr)) {}
            ~ComGuard() { if (initialized) CoUninitialize(); }
        } comGuard(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));

        bool success = true;

        // Run installation steps
        try {
            success = m_engine->RunPreChecks();
            if (!success || m_engine->IsCancelled()) {
                CallAfter([this]() { OnInstallFailed(L"Pre-installation checks failed"); });
                return;
            }

            success = m_engine->RunBackup();
            if (!success || m_engine->IsCancelled()) {
                CallAfter([this]() { OnInstallFailed(L"Backup failed"); });
                return;
            }

            success = m_engine->RunFileInstallation();
            if (!success || m_engine->IsCancelled()) {
                CallAfter([this]() { OnInstallFailed(L"File installation failed"); });
                return;
            }

            success = m_engine->RunDCSIntegration();
            if (!success || m_engine->IsCancelled()) {
                CallAfter([this]() { OnInstallFailed(L"DCS integration failed"); });
                return;
            }

            success = m_engine->RunSystemIntegration();
            if (!success || m_engine->IsCancelled()) {
                CallAfter([this]() { OnInstallFailed(L"System integration failed"); });
                return;
            }

            success = m_engine->RunPostInstall();
            if (!success || m_engine->IsCancelled()) {
                CallAfter([this]() { OnInstallFailed(L"Post-installation failed"); });
                return;
            }

            // Success!
            CallAfter([this]() { OnInstallComplete(true); });

        } catch (const std::exception& ex) {
            wxString error = wxString::Format(L"Exception: %s", ex.what());
            CallAfter([this, error]() { OnInstallFailed(error); });
        } catch (...) {
            CallAfter([this]() { OnInstallFailed(L"Unknown exception occurred"); });
        }
    });

    // Do NOT detach — the destructor joins the thread on early close to
    // prevent use-after-free on m_engine and page members.
}

void ProgressPage::OnProgress(int percent, const wxString& msg) {
    m_gauge->SetValue(percent);
    m_statusText->SetLabel(msg);

    // Append to log
    m_logOutput->AppendText(msg + L"\n");
}

void ProgressPage::OnInstallComplete(bool success) {
    m_installComplete = true;
    m_installSuccess = success;

    if (success) {
        m_gauge->SetValue(100);
        m_statusText->SetLabel(L"Installation completed successfully!");
        m_logOutput->AppendText(L"\n========================================\n");
        m_logOutput->AppendText(L"Installation completed successfully!\n");
        m_logOutput->AppendText(L"========================================\n");

        m_config.installationComplete = true;

        // Clear rollback stack (successful installation)
        m_rollback.Clear();
    } else {
        m_statusText->SetLabel(L"Installation failed!");
        m_statusText->SetForegroundColour(*wxRED);
    }

    // Disable cancel, enable next
    m_cancelBtn->Enable(false);
    wxWindow* nextBtn = GetParent()->FindWindow(wxID_FORWARD);
    if (nextBtn) nextBtn->Enable(true);
}

void ProgressPage::OnInstallFailed(const wxString& errorMsg) {
    m_installComplete = true;
    m_installSuccess = false;

    m_statusText->SetLabel(L"Installation failed: " + errorMsg);
    m_statusText->SetForegroundColour(*wxRED);
    m_logOutput->AppendText(L"\n========================================\n");
    m_logOutput->AppendText(L"ERROR: " + errorMsg + L"\n");
    m_logOutput->AppendText(L"========================================\n");

    // Trigger rollback
    m_logOutput->AppendText(L"\nRolling back changes...\n");
    m_rollback.Rollback(m_logger);
    m_logOutput->AppendText(L"Rollback complete.\n");

    m_config.rollbackPerformed = true;

    // Disable cancel, enable next to go to completion page
    m_cancelBtn->Enable(false);
    wxWindow* nextBtn = GetParent()->FindWindow(wxID_FORWARD);
    if (nextBtn) nextBtn->Enable(true);
}

void ProgressPage::OnCancel(wxCommandEvent& evt) {
    int answer = wxMessageBox(
        L"Are you sure you want to cancel the installation?\n"
        L"Any changes made so far will be rolled back.",
        L"Cancel Installation",
        wxYES_NO | wxICON_QUESTION, this);

    if (answer == wxYES && m_engine) {
        m_engine->RequestCancel();
        m_cancelBtn->Enable(false);
    }
}
