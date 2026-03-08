#pragma once

#include <wx/wx.h>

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

private:
    // Owned by the app; passed into the wizard
    InstallerConfig  m_config;
    InstallLogger*   m_logger   = nullptr;
    RollbackManager* m_rollback = nullptr;
};

wxDECLARE_APP(InstallerApp);
