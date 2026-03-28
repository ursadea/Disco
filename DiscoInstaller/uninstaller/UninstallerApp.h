#pragma once

#include <wx/wx.h>
#include <string>

class UninstallerWizard;

// ============================================================================
// UninstallerApp - wxApp entry point for the uninstaller
// ============================================================================

class UninstallerApp : public wxApp {
public:
    bool OnInit() override;
    int  OnExit() override;

private:
    std::wstring FindInstallLog();
};

wxDECLARE_APP(UninstallerApp);
