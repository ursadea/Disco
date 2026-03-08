#pragma once

#include "InstallerConfig.h"
#include <string>

// ============================================================================
// SystemProbe - Collects system information before installation
// ============================================================================

class SystemProbe {
public:
    SystemProbe() = default;
    ~SystemProbe() = default;

    // Returns false if the system cannot run the installer at all
    bool Probe(InstallerConfig& config);

private:
    bool CheckWindowsVersion(InstallerConfig& config);
    bool CheckAdminPrivileges(InstallerConfig& config);
    bool CheckArchitecture(InstallerConfig& config);
    bool CheckDiskSpace(InstallerConfig& config, const std::wstring& targetDrive);
    bool DetectExistingInstallation(InstallerConfig& config);
    void DetectDCSInstallations(InstallerConfig& config);
    void CheckConflicts(InstallerConfig& config);
};
