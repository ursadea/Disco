#pragma once

#include <wx/wx.h>
#include <memory>

// Forward declarations
class InstallLogger;
class RollbackManager;

// Must include InstallerConfig since we use it as a member variable
#include "engine/InstallerConfig.h"

// ============================================================================
// InstallerApp - wxApp entry point for the installer
// ============================================================================

class InstallerApp : public wxApp {
public:
    bool OnInit() override;
    int  OnExit() override;

    // Called by wxWidgets when an exception escapes the event loop.
    // Without this override the default behaviour re-throws, which
    // terminates the process silently in a SUBSYSTEM:WINDOWS binary.
    bool OnExceptionInMainLoop() override;

private:
    // Actual implementation; wrapped by OnInit() in a top-level try/catch.
    bool OnInitImpl();
    // Owned by the app; passed into the wizard
    InstallerConfig  m_config;
    std::unique_ptr<InstallLogger> m_logger;
    std::unique_ptr<RollbackManager> m_rollback;
};

wxDECLARE_APP(InstallerApp);
