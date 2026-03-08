#pragma once

#include "../engine/InstallerConfig.h"
#include <string>
#include <vector>

// Forward declarations
class InstallLogger;
class RollbackManager;

// ============================================================================
// DCSIntegration - Orchestrates DCS integration steps
// ============================================================================

class DCSIntegration {
public:
    static bool RunInstall(InstallerConfig& config,
                           InstallLogger& logger,
                           RollbackManager& rollback);

    static bool RunUninstall(const std::vector<std::wstring>& exportLuaPaths,
                             InstallLogger& logger);
};
