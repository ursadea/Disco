#include "UninstallProgressDlg.h"
#include "../engine/UninstallEngine.h"
#include "../../installer/logging/InstallLogger.h"
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/gauge.h>
#include <wx/textctrl.h>
#include <wx/button.h>
#include <wx/msgdlg.h>
#include <windows.h>

UninstallProgressDlg::UninstallProgressDlg(wxWindow* parent,
                                           const std::wstring& logPath,
                                           UninstallMode mode)
    : wxDialog(parent, wxID_ANY, L"Uninstalling...",
               wxDefaultPosition, wxSize(600, 450),
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      m_logPath(logPath), m_mode(mode), m_uninstallComplete(false), m_uninstallSuccess(false),
      m_alive(std::make_shared<std::atomic<bool>>(true)) {

    // Main sizer
    wxBoxSizer* mainSizer = new wxBoxSizer(wxVERTICAL);

    // Title
    wxStaticText* title = new wxStaticText(this, wxID_ANY,
        L"Uninstalling Disco Flight Assistant");
    wxFont titleFont = title->GetFont();
    titleFont.SetPointSize(12);
    titleFont.SetWeight(wxFONTWEIGHT_BOLD);
    title->SetFont(titleFont);
    mainSizer->Add(title, 0, wxALL, 15);

    // Progress gauge
    m_gauge = new wxGauge(this, wxID_ANY, 100);
    mainSizer->Add(m_gauge, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15);

    // Status text
    m_statusText = new wxStaticText(this, wxID_ANY, L"Preparing...");
    mainSizer->Add(m_statusText, 0, wxLEFT | wxRIGHT | wxBOTTOM, 15);

    // Log output
    m_logOutput = new wxTextCtrl(this, wxID_ANY, wxEmptyString,
        wxDefaultPosition, wxDefaultSize,
        wxTE_MULTILINE | wxTE_READONLY | wxTE_WORDWRAP);
    wxFont logFont(8, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
    m_logOutput->SetFont(logFont);
    mainSizer->Add(m_logOutput, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15);

    // Buttons
    wxBoxSizer* buttonSizer = new wxBoxSizer(wxHORIZONTAL);

    m_cancelBtn = new wxButton(this, wxID_ANY, L"Cancel");
    m_cancelBtn->Bind(wxEVT_BUTTON, &UninstallProgressDlg::OnCancel, this);
    buttonSizer->Add(m_cancelBtn, 0);

    m_closeBtn = new wxButton(this, wxID_OK, L"Close");
    m_closeBtn->Enable(false);
    buttonSizer->Add(m_closeBtn, 0, wxLEFT, 5);

    mainSizer->Add(buttonSizer, 0, wxALIGN_RIGHT | wxALL, 15);

    SetSizer(mainSizer);
    Centre();

    // Bind show event to start uninstall
    Bind(wxEVT_SHOW, [this](wxShowEvent& evt) {
        if (evt.IsShown()) {
            CallAfter([this]() { StartUninstall(); });
        }
    });
}

UninstallProgressDlg::~UninstallProgressDlg() {
    // Signal alive flag before joining so any queued CallAfter lambdas skip
    // touching `this` after the window memory is freed.
    m_alive->store(false);
    // Wait for worker thread if still running
    if (m_workerThread.joinable()) {
        if (m_engine) {
            m_engine->RequestCancel();
        }
        m_workerThread.join();
    }
}

void UninstallProgressDlg::StartUninstall() {
    // Get temp directory for logger
    wchar_t tempPath[MAX_PATH];
    GetTempPathW(MAX_PATH, tempPath);
    std::wstring loggerPath = std::wstring(tempPath) + L"DiscoUninstaller.log";

    InstallLogger* logger = new InstallLogger(loggerPath);

    // Create engine
    m_engine = std::make_unique<UninstallEngine>(m_mode, *logger);

    // Set progress callback
    auto alive = m_alive;
    m_engine->SetProgressCallback([this, alive](int percent, const std::wstring& statusMsg) {
        wxString wxMsg(statusMsg);
        CallAfter([this, alive, percent, wxMsg]() {
            if (!alive->load()) return;
            OnProgress(percent, wxMsg);
        });
    });

    // Start worker thread.
    // logger ownership is transferred into the lambda; it is deleted exactly once
    // at the end of the thread function regardless of which exit path is taken.
    // alive is captured so every CallAfter lambda can bail out if the dialog
    // has already been destroyed by the time the event fires.
    m_workerThread = std::thread([this, logger, alive]() {
        std::unique_ptr<InstallLogger> loggerOwner(logger);
        bool success = true;

        try {
            // Load install log
            success = m_engine->LoadInstallLog(m_logPath);
            if (!success) {
                CallAfter([this, alive]() {
                    if (!alive->load()) return;
                    OnUninstallComplete(false, L"Failed to load installation log");
                });
                return;
            }

            // Run uninstall steps based on mode
            if (m_mode == UninstallMode::DCSIntegrationOnly) {
                // Only remove DCS integration
                success = m_engine->RemoveDCSIntegration();
            } else {
                // Complete or KeepUserData mode

                // Prepare cleanup tool early (before removing files) so we have a copy
                if (m_mode == UninstallMode::Complete) {
                    if (!m_engine->PrepareCleanupTool(GetCurrentProcessId())) {
                        CallAfter([this, alive]() {
                            if (!alive->load()) return;
                            OnUninstallComplete(false, L"Failed to prepare cleanup tool");
                        });
                        return;
                    }
                }

                // Remove DCS integration
                success = m_engine->RemoveDCSIntegration();
                if (!success) {
                    CallAfter([this, alive]() {
                        if (!alive->load()) return;
                        OnUninstallComplete(false, L"Failed to remove DCS integration");
                    });
                    return;
                }

                // Remove shortcuts
                success = m_engine->RemoveShortcuts();
                if (!success) {
                    CallAfter([this, alive]() {
                        if (!alive->load()) return;
                        OnUninstallComplete(false, L"Failed to remove shortcuts");
                    });
                    return;
                }

                // Remove firewall rules
                success = m_engine->RemoveFirewallRules();
                if (!success) {
                    CallAfter([this, alive]() {
                        if (!alive->load()) return;
                        OnUninstallComplete(false, L"Failed to remove firewall rules");
                    });
                    return;
                }

                // Remove registry entries
                success = m_engine->RemoveRegistry();
                if (!success) {
                    CallAfter([this, alive]() {
                        if (!alive->load()) return;
                        OnUninstallComplete(false, L"Failed to remove registry entries");
                    });
                    return;
                }

                // Remove files (skip in KeepUserData mode)
                if (m_mode != UninstallMode::KeepUserData) {
                    success = m_engine->RemoveFiles();
                    if (!success) {
                        CallAfter([this, alive]() {
                            if (!alive->load()) return;
                            OnUninstallComplete(false, L"Failed to remove files");
                        });
                        return;
                    }
                }

                // In Complete mode, launch the cleanup tool to remove the install
                // directory after this process exits.
                if (m_mode == UninstallMode::Complete) {
                    if (!m_engine->LaunchCleanupTool()) {
                        CallAfter([this, alive]() {
                            if (!alive->load()) return;
                            OnUninstallComplete(false, L"Failed to launch cleanup tool");
                        });
                        return;
                    }
                }

                // Verify
                success = m_engine->Verify();
            }

            // Success!
            CallAfter([this, alive, success]() {
                if (!alive->load()) return;
                OnUninstallComplete(success, wxEmptyString);
            });

        } catch (const std::exception& ex) {
            wxString error = wxString::Format(L"Exception: %s", ex.what());
            CallAfter([this, alive, error]() {
                if (!alive->load()) return;
                OnUninstallComplete(false, error);
            });
        } catch (...) {
            CallAfter([this, alive]() {
                if (!alive->load()) return;
                OnUninstallComplete(false, L"Unknown exception");
            });
        }
        // loggerOwner destructor deletes logger here — always, on every path
    });
}

void UninstallProgressDlg::OnProgress(int percent, const wxString& msg) {
    m_gauge->SetValue(percent);
    m_statusText->SetLabel(msg);
    m_logOutput->AppendText(msg + L"\n");
}

void UninstallProgressDlg::OnUninstallComplete(bool success, const wxString& errorMsg) {
    m_uninstallComplete = true;
    m_uninstallSuccess = success;

    if (success) {
        m_gauge->SetValue(100);
        m_statusText->SetLabel(L"Uninstall completed successfully!");
        m_logOutput->AppendText(L"\n========================================\n");
        m_logOutput->AppendText(L"Uninstall completed successfully!\n");
        if (m_mode == UninstallMode::Complete) {
            m_logOutput->AppendText(L"The installation directory will be removed momentarily.\n");
        }
        m_logOutput->AppendText(L"========================================\n");

        wxMessageBox(L"Disco Flight Assistant has been successfully uninstalled.",
                     L"Uninstall Complete",
                     wxOK | wxICON_INFORMATION, this);
    } else {
        m_statusText->SetLabel(L"Uninstall failed!");
        m_statusText->SetForegroundColour(*wxRED);

        wxString fullMsg = L"Uninstall failed";
        if (!errorMsg.IsEmpty()) {
            fullMsg += L": " + errorMsg;
        }

        m_logOutput->AppendText(L"\n========================================\n");
        m_logOutput->AppendText(L"ERROR: " + fullMsg + L"\n");
        m_logOutput->AppendText(L"========================================\n");

        wxMessageBox(fullMsg, L"Uninstall Failed",
                     wxOK | wxICON_ERROR, this);
    }

    // Disable cancel, enable close
    m_cancelBtn->Enable(false);
    m_closeBtn->Enable(true);
}

void UninstallProgressDlg::OnCancel(wxCommandEvent& evt) {
    int answer = wxMessageBox(
        L"Are you sure you want to cancel the uninstallation?",
        L"Cancel Uninstall",
        wxYES_NO | wxICON_QUESTION, this);

    if (answer == wxYES && m_engine) {
        m_engine->RequestCancel();
        m_cancelBtn->Enable(false);
    }
}
