#pragma once

#include <wx/dialog.h>
#include <atomic>
#include <memory>
#include <thread>

class UninstallEngine;
enum class UninstallMode;
class wxGauge;
class wxStaticText;
class wxTextCtrl;
class wxButton;

// ============================================================================
// UninstallProgressDlg - Progress dialog for uninstallation
// ============================================================================

class UninstallProgressDlg : public wxDialog {
public:
    UninstallProgressDlg(wxWindow* parent,
                         const std::wstring& logPath,
                         UninstallMode mode);
    ~UninstallProgressDlg();

    void StartUninstall();

private:
    wxGauge*       m_gauge;
    wxStaticText*  m_statusText;
    wxTextCtrl*    m_logOutput;
    wxButton*      m_cancelBtn;
    wxButton*      m_closeBtn;

    std::wstring   m_logPath;
    UninstallMode  m_mode;

    std::unique_ptr<UninstallEngine> m_engine;
    std::thread    m_workerThread;

    // Alive flag: set to false in the destructor before joining the worker
    // thread so that any queued CallAfter lambdas that fire after the window
    // is destroyed check the flag and skip touching `this`.
    std::shared_ptr<std::atomic<bool>> m_alive;

    bool m_uninstallComplete;
    bool m_uninstallSuccess;

    void OnProgress(int percent, const wxString& msg);
    void OnUninstallComplete(bool success, const wxString& errorMsg = wxEmptyString);
    void OnCancel(wxCommandEvent& evt);
};
